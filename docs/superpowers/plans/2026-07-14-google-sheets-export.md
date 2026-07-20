# Google Sheets Export Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace PCGames.exe's local `.xlsx` output (via xlnt) with a live update to a shared Google Sheet, using a Python helper script for the actual API call.

**Architecture:** `main.cpp` keeps its directory-scanning logic, serializes the result to a temp JSON file, and shells out to `update_sheet.py`, which authenticates with a service-account key and writes the data into a tab (named after the source drive's label) of the target spreadsheet via the Sheets API.

**Tech Stack:** C++17 / MinGW (unchanged), Python 3 + `google-api-python-client` + `google-auth` (new), Google Sheets API v4.

## Global Constraints

- Target spreadsheet ID (fixed in code): `1dG4uQLsYkR5DtCLfirOGQuF7jBNuDNNQxbpcZXUOSGw`
- No new C++ build dependencies — the Sheets API call happens only in Python, not in `main.cpp`.
- No local `.xlsx` output; xlnt is removed from the build entirely.
- No git in this project — steps below say "save" instead of "commit". If git is added later, `service-account.json` must be excluded (it's a credential).
- CLI usage becomes `PCGames.exe <source_dir>` (the `<output_file.xlsx>` argument is dropped).
- This is a small personal utility with no existing test framework (no gtest/Catch2, no pytest). This plan adds a plain `unittest` test for the one pure/testable Python function (`build_values`) and uses explicit manual verification (with exact commands and expected output) for everything that requires real network/API/filesystem access — introducing a C++ test framework or mocking the Sheets API is out of scope.

---

### Task 1: Create the Google Cloud service account and share the sheet

This task is manual (you run it in a browser + Google Cloud Console), not code. It produces the credential the rest of the plan depends on.

**Files:**
- Create: `D:\Projects\PCGames\service-account.json` (downloaded key, not written by hand)

**Interfaces:**
- Produces: `service-account.json` — a Google service-account key file that `update_sheet.py` (Task 3) will load from `Path(__file__).resolve().parent / "service-account.json"`.

- [ ] **Step 1: Create/select a Google Cloud project**

  Go to https://console.cloud.google.com/ , click the project dropdown (top left), then "New Project". Name it something like `pcgames-sheets`. Wait for it to finish creating, then select it.

- [ ] **Step 2: Enable the Google Sheets API**

  With the project selected, go to https://console.cloud.google.com/apis/library/sheets.googleapis.com and click "Enable".

- [ ] **Step 3: Create a service account**

  Go to https://console.cloud.google.com/iam-admin/serviceaccounts , click "Create Service Account". Name it `pcgames-sheets-writer`. Skip the optional role-grant and "grant users access" steps (click "Done") — no project-level IAM role is needed, since access is granted by sharing the specific sheet in Step 5.

- [ ] **Step 4: Create and download a JSON key**

  On the service account's page, go to the "Keys" tab → "Add Key" → "Create new key" → JSON. This downloads a `.json` file. Move/rename it to `D:\Projects\PCGames\service-account.json`.

- [ ] **Step 5: Share the target spreadsheet with the service account**

  Open the service account's details page and copy its email address (looks like `pcgames-sheets-writer@<project-id>.iam.gserviceaccount.com`). Open https://docs.google.com/spreadsheets/d/1dG4uQLsYkR5DtCLfirOGQuF7jBNuDNNQxbpcZXUOSGw/edit , click "Share", paste that email address, give it "Editor" access, and send (uncheck "notify" if you don't want an email sent to a service account).

- [ ] **Step 6: Verify the key file is in place**

  Run:
  ```
  Test-Path D:\Projects\PCGames\service-account.json
  ```
  Expected: `True`

---

### Task 2: Add Python dependencies

**Files:**
- Create: `D:\Projects\PCGames\requirements.txt`

**Interfaces:**
- Produces: installed `google-api-python-client` and `google-auth` packages, which Task 3's `update_sheet.py` imports as `googleapiclient.discovery`, `googleapiclient.errors`, and `google.oauth2.service_account`.

- [ ] **Step 1: Write requirements.txt**

  ```
  google-api-python-client>=2.0.0
  google-auth>=2.0.0
  ```

- [ ] **Step 2: Install the dependencies**

  Run:
  ```
  pip install -r D:\Projects\PCGames\requirements.txt
  ```
  Expected: pip reports `Successfully installed ...` (or "Requirement already satisfied" on a re-run).

- [ ] **Step 3: Verify the imports work**

  Run:
  ```
  python -c "from googleapiclient.discovery import build; from google.oauth2 import service_account; print('ok')"
  ```
  Expected output: `ok`

---

### Task 3: Write update_sheet.py

**Files:**
- Create: `D:\Projects\PCGames\update_sheet.py`
- Test: `D:\Projects\PCGames\test_update_sheet.py`

**Interfaces:**
- Consumes: a JSON file (path given as `sys.argv[1]`) shaped like:
  ```json
  {
    "driveLabel": "Games",
    "totalSizeBytes": 3000,
    "totalSizeGB": 0.0000028,
    "rows": [
      {"name": "Doom", "sizeBytes": 1000, "sizeGB": 0.0000009, "lastModified": "2026-07-01"}
    ]
  }
  ```
  and `service-account.json` in the same directory as this script.
- Produces: exit code `0` on success (non-zero on any failure, with a message on stderr). This is what Task 4's `main.cpp` checks via the subprocess return code.

- [ ] **Step 1: Write the failing test for `build_values`**

  Create `D:\Projects\PCGames\test_update_sheet.py`:
  ```python
  import unittest

  from update_sheet import build_values


  class TestBuildValues(unittest.TestCase):
      def test_builds_header_rows_and_total(self):
          report = {
              "driveLabel": "Games",
              "totalSizeBytes": 3000,
              "totalSizeGB": 0.0000028,
              "rows": [
                  {"name": "Doom", "sizeBytes": 1000, "sizeGB": 0.0000009, "lastModified": "2026-07-01"},
                  {"name": "Quake", "sizeBytes": 2000, "sizeGB": 0.0000019, "lastModified": "2026-07-02"},
              ],
          }

          values = build_values(report)

          self.assertEqual(
              values[0],
              ["Directory Name", "Size (bytes)", "Size (GB)", "Last Modified Date"],
          )
          self.assertEqual(values[1], ["Doom", 1000, 0.0000009, "2026-07-01"])
          self.assertEqual(values[2], ["Quake", 2000, 0.0000019, "2026-07-02"])
          self.assertEqual(values[3], ["TOTAL", 3000, 0.0000028, ""])


  if __name__ == "__main__":
      unittest.main()
  ```

- [ ] **Step 2: Run the test to verify it fails**

  Run:
  ```
  python -m unittest D:\Projects\PCGames\test_update_sheet.py -v
  ```
  Expected: `ModuleNotFoundError: No module named 'update_sheet'` (the module doesn't exist yet).

- [ ] **Step 3: Write update_sheet.py**

  Create `D:\Projects\PCGames\update_sheet.py`:
  ```python
  import json
  import sys
  from pathlib import Path

  from google.oauth2 import service_account
  from googleapiclient.discovery import build
  from googleapiclient.errors import HttpError

  SPREADSHEET_ID = "1dG4uQLsYkR5DtCLfirOGQuF7jBNuDNNQxbpcZXUOSGw"
  SCOPES = ["https://www.googleapis.com/auth/spreadsheets"]
  SCRIPT_DIR = Path(__file__).resolve().parent
  KEY_PATH = SCRIPT_DIR / "service-account.json"


  def build_values(report):
      rows = [["Directory Name", "Size (bytes)", "Size (GB)", "Last Modified Date"]]
      for row in report["rows"]:
          rows.append([row["name"], row["sizeBytes"], row["sizeGB"], row["lastModified"]])
      rows.append(["TOTAL", report["totalSizeBytes"], report["totalSizeGB"], ""])
      return rows


  def get_sheet_id(service, title):
      meta = service.spreadsheets().get(spreadsheetId=SPREADSHEET_ID).execute()
      for sheet in meta["sheets"]:
          if sheet["properties"]["title"] == title:
              return sheet["properties"]["sheetId"]
      return None


  def ensure_tab(service, title):
      sheet_id = get_sheet_id(service, title)
      if sheet_id is not None:
          return sheet_id
      request_body = {"requests": [{"addSheet": {"properties": {"title": title}}}]}
      response = service.spreadsheets().batchUpdate(
          spreadsheetId=SPREADSHEET_ID, body=request_body
      ).execute()
      return response["replies"][0]["addSheet"]["properties"]["sheetId"]


  def write_report(report):
      credentials = service_account.Credentials.from_service_account_file(
          str(KEY_PATH), scopes=SCOPES
      )
      service = build("sheets", "v4", credentials=credentials)
      title = report["driveLabel"]

      ensure_tab(service, title)
      values = build_values(report)

      service.spreadsheets().values().clear(
          spreadsheetId=SPREADSHEET_ID, range=f"'{title}'!A:Z"
      ).execute()
      service.spreadsheets().values().update(
          spreadsheetId=SPREADSHEET_ID,
          range=f"'{title}'!A1",
          valueInputOption="USER_ENTERED",
          body={"values": values},
      ).execute()


  def main():
      if len(sys.argv) != 2:
          print("Usage: update_sheet.py <report.json>", file=sys.stderr)
          return 1

      report_path = Path(sys.argv[1])
      try:
          report = json.loads(report_path.read_text(encoding="utf-8"))
      except (OSError, json.JSONDecodeError) as exc:
          print(f"Error: failed to read report file '{report_path}': {exc}", file=sys.stderr)
          return 1

      try:
          write_report(report)
      except FileNotFoundError:
          print(f"Error: service account key not found at '{KEY_PATH}'", file=sys.stderr)
          return 1
      except HttpError as exc:
          print(f"Error: Google Sheets API request failed: {exc}", file=sys.stderr)
          return 1

      print(f"Google Sheet updated: tab '{report['driveLabel']}'")
      return 0


  if __name__ == "__main__":
      sys.exit(main())
  ```

- [ ] **Step 4: Run the test to verify it passes**

  Run:
  ```
  python -m unittest D:\Projects\PCGames\test_update_sheet.py -v
  ```
  Expected: `test_builds_header_rows_and_total ... ok`, `OK` at the end.

- [ ] **Step 5: Manually verify the real API path with a sample report**

  Create a sample file `D:\Projects\PCGames\sample_report.json`:
  ```json
  {
    "driveLabel": "TestTab",
    "totalSizeBytes": 3000,
    "totalSizeGB": 0.0000028,
    "rows": [
      {"name": "Doom", "sizeBytes": 1000, "sizeGB": 0.0000009, "lastModified": "2026-07-01"},
      {"name": "Quake", "sizeBytes": 2000, "sizeGB": 0.0000019, "lastModified": "2026-07-02"}
    ]
  }
  ```
  Run:
  ```
  python D:\Projects\PCGames\update_sheet.py D:\Projects\PCGames\sample_report.json
  ```
  Expected on stdout: `Google Sheet updated: tab 'TestTab'`
  Expected exit code: `0` (check with `echo $LASTEXITCODE` in PowerShell)

  Then open https://docs.google.com/spreadsheets/d/1dG4uQLsYkR5DtCLfirOGQuF7jBNuDNNQxbpcZXUOSGw/edit and confirm a new tab named `TestTab` exists with the header row, the `Doom`/`Quake` rows, and a `TOTAL` row matching the sample data. Delete this test tab afterward and delete `sample_report.json` — they were only for verification.

---

### Task 4: Rewrite main.cpp to emit JSON and call update_sheet.py

**Files:**
- Modify: `D:\Projects\PCGames\main.cpp` (full rewrite of the body from the xlnt-based version)

**Interfaces:**
- Consumes: `update_sheet.py` (Task 3), located via `getExecutableDir() / "update_sheet.py"`; the script's exit code.
- Produces: a temp JSON file matching the shape Task 3's `update_sheet.py` expects (`driveLabel`, `totalSizeBytes`, `totalSizeGB`, `rows: [{name, sizeBytes, sizeGB, lastModified}]`).

- [ ] **Step 1: Replace main.cpp**

  Replace the full contents of `D:\Projects\PCGames\main.cpp` with:
  ```cpp
  #include <iostream>
  #include <filesystem>
  #include <string>
  #include <vector>
  #include <cstdint>
  #include <iomanip>
  #include <sstream>
  #include <fstream>
  #include <windows.h>

  namespace fs = std::filesystem;

  struct DirEntryReport {
      std::string name;
      uintmax_t sizeBytes;
      double sizeGB;
      std::string lastModified;
  };

  uintmax_t getDirectorySize(const fs::path& dir) {
      uintmax_t size = 0;
      for (const auto& entry : fs::recursive_directory_iterator(dir)) {
          if (entry.is_regular_file()) {
              size += fs::file_size(entry.path());
          }
      }
      return size;
  }

  bool isHidden(const fs::path& path) {
      std::string name = path.filename().string();
      return (!name.empty() && name[0] == '.');
  }

  bool isExcluded(const std::string& name) {
      static const std::vector<std::string> excluded = {
          "$RECYCLE.BIN",
          "System Volume Information"
      };
      for (const auto& ex : excluded) {
          if (name == ex) return true;
      }
      return false;
  }

  std::string getDriveLabel(const std::string& path) {
      char volumeName[MAX_PATH + 1] = {0};
      if (GetVolumeInformationA(
              path.c_str(), volumeName, MAX_PATH,
              nullptr, nullptr, nullptr, nullptr, 0)) {
          std::string label(volumeName);
          if (!label.empty()) {
              return label;
          }
      }
      return "Drive";
  }

  std::string formatDate(const fs::file_time_type& ftime) {
      auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
          ftime - fs::file_time_type::clock::now()
          + std::chrono::system_clock::now()
      );
      std::time_t cftime = std::chrono::system_clock::to_time_t(sctp);
      std::tm tm{};
      localtime_s(&tm, &cftime);

      std::ostringstream oss;
      oss << std::put_time(&tm, "%Y-%m-%d");
      return oss.str();
  }

  std::string jsonEscape(const std::string& s) {
      std::string out;
      out.reserve(s.size());
      for (char c : s) {
          switch (c) {
              case '"': out += "\\\""; break;
              case '\\': out += "\\\\"; break;
              case '\n': out += "\\n"; break;
              case '\r': out += "\\r"; break;
              case '\t': out += "\\t"; break;
              default:
                  if (static_cast<unsigned char>(c) < 0x20) {
                      std::ostringstream oss;
                      oss << "\\u" << std::hex << std::setw(4) << std::setfill('0') << (int)c;
                      out += oss.str();
                  } else {
                      out += c;
                  }
          }
      }
      return out;
  }

  std::string getExecutableDir() {
      char buffer[MAX_PATH];
      GetModuleFileNameA(nullptr, buffer, MAX_PATH);
      return fs::path(buffer).parent_path().string();
  }

  void writeReportJson(const fs::path& jsonPath, const std::string& driveLabel,
                        const std::vector<DirEntryReport>& entries,
                        uintmax_t totalSizeBytes, double totalSizeGB) {
      std::ofstream out(jsonPath);
      out << "{\n";
      out << "  \"driveLabel\": \"" << jsonEscape(driveLabel) << "\",\n";
      out << "  \"totalSizeBytes\": " << totalSizeBytes << ",\n";
      out << "  \"totalSizeGB\": " << totalSizeGB << ",\n";
      out << "  \"rows\": [\n";
      for (size_t i = 0; i < entries.size(); ++i) {
          const auto& e = entries[i];
          out << "    {\"name\": \"" << jsonEscape(e.name)
              << "\", \"sizeBytes\": " << e.sizeBytes
              << ", \"sizeGB\": " << e.sizeGB
              << ", \"lastModified\": \"" << jsonEscape(e.lastModified) << "\"}";
          out << (i + 1 < entries.size() ? ",\n" : "\n");
      }
      out << "  ]\n";
      out << "}\n";
  }

  int main(int argc, char* argv[]) {
      if (argc < 2) {
          std::cerr << "Usage: " << argv[0] << " <source_dir>\n";
          return 1;
      }

      std::string sourceDir = argv[1];
      std::string driveLabel = getDriveLabel(sourceDir.substr(0, 3));

      std::vector<DirEntryReport> entries;
      uintmax_t totalSize = 0;

      for (const auto& entry : fs::directory_iterator(sourceDir)) {
          if (entry.is_directory() && !isHidden(entry.path())) {
              std::string dirName = entry.path().filename().string();
              if (isExcluded(dirName)) continue;

              const std::string tag = "[FitGirl Repack]";
              size_t pos = dirName.find(tag);
              if (pos != std::string::npos) {
                  dirName.erase(pos, tag.length());
              }

              uintmax_t dirSize = getDirectorySize(entry.path());
              totalSize += dirSize;

              double dirSizeGB = static_cast<double>(dirSize) / (1024.0 * 1024.0 * 1024.0);
              std::string lastModified = formatDate(fs::last_write_time(entry.path()));

              entries.push_back({dirName, dirSize, dirSizeGB, lastModified});
          }
      }

      double totalSizeGB = static_cast<double>(totalSize) / (1024.0 * 1024.0 * 1024.0);

      fs::path jsonPath = fs::temp_directory_path() /
          ("pcgames_report_" + std::to_string(GetCurrentProcessId()) + ".json");
      writeReportJson(jsonPath, driveLabel, entries, totalSize, totalSizeGB);

      fs::path scriptPath = fs::path(getExecutableDir()) / "update_sheet.py";
      std::string command = "python \"" + scriptPath.string() + "\" \"" + jsonPath.string() + "\"";
      int result = std::system(command.c_str());

      if (result != 0) {
          std::cerr << "Error: failed to update Google Sheet (see output above). "
                       "Report left at '" << jsonPath.string() << "'\n";
          return 1;
      }

      std::error_code ec;
      fs::remove(jsonPath, ec);

      std::cout << "Google Sheet updated for drive '" << driveLabel << "'\n";
      return 0;
  }
  ```

- [ ] **Step 2: Save**

  This project has no git set up, so there is no commit step — the file is already saved on disk.

---

### Task 5: Update the build files

**Files:**
- Modify: `D:\Projects\PCGames\CMakeLists.txt`
- Modify: `D:\Projects\PCGames\compile.bat`

**Interfaces:**
- Consumes: nothing new.
- Produces: `PCGames.exe` built without linking xlnt, and `update_sheet.py` / `requirements.txt` present alongside it for Task 4's `main.cpp` to find and invoke at runtime.

- [ ] **Step 1: Rewrite CMakeLists.txt**

  Replace the full contents of `D:\Projects\PCGames\CMakeLists.txt` with:
  ```cmake
  cmake_minimum_required(VERSION 3.14)
  project(PCGamesProject)

  set(CMAKE_CXX_STANDARD 17)

  add_executable(PCGames main.cpp)

  if (MINGW)
    target_link_options(PCGames PRIVATE -static-libgcc -static-libstdc++ -static)
  endif()
  ```

- [ ] **Step 2: Rewrite compile.bat**

  Replace the full contents of `D:\Projects\PCGames\compile.bat` with:
  ```bat
  @echo off
  REM ===========================================
  REM Build and run PCGames project
  REM ===========================================

  REM Ensure running as Administrator for Chocolatey installs
  net session >nul 2>&1
  if %errorlevel% neq 0 (
      echo Please run this script as Administrator.
      exit /b 1
  )

  REM Check dependencies
  where cmake  >nul 2>nul || choco install cmake -y
  where g++    >nul 2>nul || choco install mingw -y
  where git    >nul 2>nul || choco install git -y
  where python >nul 2>nul || choco install python -y

  REM Install/update Python dependencies for update_sheet.py
  pip install -q -r requirements.txt

  REM Clean build folder
  if exist build rmdir /s /q build
  mkdir build
  cd build

  REM Configure project with MinGW Makefiles, output exe to root
  cmake -G "MinGW Makefiles" -DCMAKE_RUNTIME_OUTPUT_DIRECTORY=.. -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ..

  REM Build with mingw32-make
  mingw32-make || exit /b 1

  cd ..

  REM Run the program with arguments (source_dir)
  PCGames.exe %1
  ```

- [ ] **Step 3: Save**

  No git in this project — files are already saved on disk.

---

### Task 6: Build and end-to-end verification

**Files:**
- None created/modified — this task exercises Tasks 1-5 together.

**Interfaces:**
- Consumes: `PCGames.exe`, `update_sheet.py`, `requirements.txt`, `service-account.json`, all in `D:\Projects\PCGames`.

- [ ] **Step 1: Build**

  Run (from an elevated/Administrator PowerShell, since `compile.bat` checks for admin):
  ```
  D:\Projects\PCGames\compile.bat D:\SomeRealGamesFolder
  ```
  Replace `D:\SomeRealGamesFolder` with a real directory on your machine that has a few subdirectories in it. Expected: the build succeeds (`mingw32-make` reports no errors), then the program runs and prints:
  ```
  Google Sheet updated for drive '<your drive label>'
  ```

- [ ] **Step 2: Verify in the browser**

  Open https://docs.google.com/spreadsheets/d/1dG4uQLsYkR5DtCLfirOGQuF7jBNuDNNQxbpcZXUOSGw/edit and confirm:
  - A tab named after your drive's volume label exists (created if it wasn't there before).
  - It has the header row (`Directory Name`, `Size (bytes)`, `Size (GB)`, `Last Modified Date`), one row per subdirectory of the folder you scanned, and a `TOTAL` row.
  - Directory names that contained `[FitGirl Repack]` have that tag stripped, matching the old xlnt behavior.

- [ ] **Step 3: Verify re-running updates in place rather than duplicating**

  Run the same command again:
  ```
  D:\Projects\PCGames\compile.bat D:\SomeRealGamesFolder
  ```
  Expected: the same tab is cleared and rewritten (row count and values match the current directory state) — no duplicate tabs, no leftover stale rows below the new TOTAL row.

---

### Task 7: Remove xlnt and clean up

**Files:**
- Delete: `D:\Projects\PCGames\xlnt`
- Delete: `D:\Projects\PCGames\build`

**Interfaces:**
- Consumes: nothing — this only runs after Task 6 has verified the new flow works end-to-end.

- [ ] **Step 1: Confirm Task 6 passed**

  Do not proceed unless both verification steps in Task 6 succeeded — `xlnt/` is the only copy of that dependency, and deleting it before confirming the new path works removes your fallback.

- [ ] **Step 2: Delete the xlnt and build folders**

  Run:
  ```
  Remove-Item -Recurse -Force D:\Projects\PCGames\xlnt
  Remove-Item -Recurse -Force D:\Projects\PCGames\build
  ```

- [ ] **Step 3: Rebuild to confirm nothing depended on the deleted folders**

  Run:
  ```
  D:\Projects\PCGames\compile.bat D:\SomeRealGamesFolder
  ```
  Expected: same successful build and Google Sheet update as Task 6, with `build/` regenerated fresh and no reference to `xlnt/` anywhere in the build output.
