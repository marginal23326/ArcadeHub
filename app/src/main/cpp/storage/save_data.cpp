#include "storage/save_data.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

void SaveData::open(const std::string& path, const std::string& legacyXmlPath) {
    path_ = path;
    values_.clear();
    dirty_ = false;
    if (!read() && !legacyXmlPath.empty()) {
        importLegacy(legacyXmlPath);
        flush();
    }
}

bool SaveData::read() {
    FILE* file = std::fopen(path_.c_str(), "r");
    if (!file) return false;
    char line[256];
    while (std::fgets(line, sizeof(line), file)) {
        char* separator = std::strchr(line, '=');
        if (!separator) continue;
        *separator = '\0';
        values_[line] = std::atoi(separator + 1);
    }
    std::fclose(file);
    return true;
}

// Reads entries of the form <int name="KEY" value="123" />.
void SaveData::importLegacy(const std::string& xmlPath) {
    FILE* file = std::fopen(xmlPath.c_str(), "r");
    if (!file) return;
    char line[512];
    while (std::fgets(line, sizeof(line), file)) {
        char key[128];
        int value = 0;
        const char* tag = std::strstr(line, "<int name=\"");
        if (tag && std::sscanf(tag, "<int name=\"%127[^\"]\" value=\"%d\"", key, &value) == 2) {
            values_[key] = value;
            dirty_ = true;
        }
    }
    std::fclose(file);
}

int SaveData::get(const std::string& key, int fallback) const {
    const auto it = values_.find(key);
    return it != values_.end() ? it->second : fallback;
}

void SaveData::set(const std::string& key, int value) {
    const auto it = values_.find(key);
    if (it != values_.end() && it->second == value) return;
    values_[key] = value;
    dirty_ = true;
}

bool SaveData::raise(const std::string& key, int value) {
    if (value <= get(key)) return false;
    set(key, value);
    return true;
}

void SaveData::flush() {
    if (!dirty_ || path_.empty()) return;
    const std::string temporary = path_ + ".tmp";
    FILE* file = std::fopen(temporary.c_str(), "w");
    if (!file) return;
    bool ok = true;
    for (const auto& [key, value] : values_) {
        ok = ok && std::fprintf(file, "%s=%d\n", key.c_str(), value) > 0;
    }
    ok = std::fclose(file) == 0 && ok;
#ifdef _WIN32
    std::remove(path_.c_str());  // Windows will not rename over a file
#endif
    // Rename is atomic, so a power cut leaves either the old or the new file.
    if (ok && std::rename(temporary.c_str(), path_.c_str()) == 0) dirty_ = false;
}
