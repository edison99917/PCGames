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


def quote_sheet_title(title):
    return title.replace("'", "''")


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

    escaped_title = quote_sheet_title(title)
    service.spreadsheets().values().clear(
        spreadsheetId=SPREADSHEET_ID, range=f"'{escaped_title}'!A:Z"
    ).execute()
    service.spreadsheets().values().update(
        spreadsheetId=SPREADSHEET_ID,
        range=f"'{escaped_title}'!A1",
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
    except Exception as exc:
        print(f"Error: failed to update Google Sheet: {exc}", file=sys.stderr)
        return 1

    print(f"Google Sheet updated: tab '{report['driveLabel']}'")
    return 0


if __name__ == "__main__":
    sys.exit(main())
