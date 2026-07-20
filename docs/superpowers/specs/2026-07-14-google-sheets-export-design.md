# Design: Export directory report to Google Sheets instead of local .xlsx

## Context

`PCGames.exe <source_dir> <output_file.xlsx>` scans the top-level directories of
`source_dir`, computes sizes, last-modified dates, and a total, then writes them
into a worksheet (named after the source drive's volume label) of a local
`.xlsx` file using the xlnt C++ library.

The goal is to replace the local `.xlsx` output with a live update to a shared
Google Sheet: https://docs.google.com/spreadsheets/d/1dG4uQLsYkR5DtCLfirOGQuF7jBNuDNNQxbpcZXUOSGw

## Decisions

- **Auth**: Google Cloud service account (JSON key). The sheet is shared with
  the service account's email like a collaborator. No browser/OAuth consent
  flow at run time.
- **Upload implementation**: C++ keeps doing the directory scan/formatting. A
  Python helper script (`update_sheet.py`, using `google-api-python-client` +
  `google-auth`) performs the actual Sheets API write. Rationale: hand-rolling
  HTTPS + JWT signing + JSON in C++ on MinGW would require adding libcurl,
  OpenSSL, and a JSON library to the build — Python's Google client libraries
  do this in a few lines.
- **Tab selection**: unchanged behavior — the tab name is the source drive's
  volume label (e.g. a drive labeled "Games" → tab "Games"), created if it
  doesn't exist in the spreadsheet.
- **Local Excel output**: removed entirely, along with the xlnt dependency
  (`xlnt/` submodule folder and the `build/` CMake output can be deleted once
  this is working).
- **CLI usage**: `PCGames.exe <source_dir>` — the second (output file)
  argument is dropped; the target spreadsheet ID is fixed in code.

## Flow

1. `main.cpp` scans `source_dir` exactly as today (sizes, GB conversion,
   last-modified date, `[FitGirl Repack]` tag stripping, excluded dirs,
   TOTAL row) but builds the result as an in-memory table instead of xlnt
   cells.
2. Writes that table to a temp JSON file (e.g.
   `%TEMP%\pcgames_report_<pid>.json`) with: `driveLabel`, and a `rows` array
   of `{name, sizeBytes, sizeGB, lastModified}` plus the computed total.
3. Invokes `python update_sheet.py <temp_json_path>` (blocking call).
4. `update_sheet.py`:
   - Loads the service-account key from `service-account.json`, located next
     to `update_sheet.py`.
   - Authenticates and opens spreadsheet ID
     `1dG4uQLsYkR5DtCLfirOGQuF7jBNuDNNQxbpcZXUOSGw`.
   - Finds the sheet/tab named `driveLabel`; creates it via
     `spreadsheets.batchUpdate` (`addSheet`) if missing.
   - Clears the tab's existing content, then writes header row + data rows +
     TOTAL row via `spreadsheets.values.update` with
     `valueInputOption=USER_ENTERED`.
   - Exits 0 on success; prints the error and exits non-zero on any failure
     (auth failure, sheet not shared with the service account, network
     error, spreadsheet/tab issues).
5. `main.cpp` checks the child process exit code: on success, deletes the
   temp JSON file and prints a confirmation; on failure, leaves the temp file
   for inspection, prints an error, and returns non-zero.

## Components changed

- `main.cpp` — remove `<xlnt/xlnt.hpp>` usage; scan into an in-memory
  structure; serialize to temp JSON; shell out to Python; handle exit code.
- `update_sheet.py` — new file implementing step 4 above.
- `CMakeLists.txt` — remove `add_subdirectory(xlnt)` and the xlnt link.
- `compile.bat` — remove xlnt/mingw-specific build assumptions as needed;
  the two-argument `PCGames.exe %1 %2` invocation becomes one argument.
- `requirements.txt` (new) — pins `google-api-python-client`,
  `google-auth`.
- `xlnt/`, `build/` — deleted once the new version is verified working.

## Out of scope

- OAuth user-consent flow (explicitly not chosen).
- Pure-C++ HTTPS/JWT implementation (explicitly not chosen).
- Any change to the directory-scanning logic itself (sizes, exclusions, tag
  stripping) — only the output destination changes.
