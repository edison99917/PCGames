#include <iostream>
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <cstdlib>
#include <stdexcept>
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
    char buffer[MAX_PATH] = {0};
    DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    if (length == 0 || length == MAX_PATH) {
        throw std::runtime_error("Failed to determine executable path");
    }
    return fs::path(buffer).parent_path().string();
}

void writeReportJson(const fs::path& jsonPath, const std::string& driveLabel,
                      const std::vector<DirEntryReport>& entries,
                      uintmax_t totalSizeBytes, double totalSizeGB) {
    std::ofstream out(jsonPath);
    out << std::fixed << std::setprecision(9);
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

    try {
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
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
