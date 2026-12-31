#pragma once

#include <map>
#include <string>

// Small integer key/value store (scores, records, settings) in a text file.
class SaveData {
public:
    // legacyXmlPath is the SharedPreferences file written by version 1.x. It is
    // imported once, when there is no save file yet.
    void open(const std::string& path, const std::string& legacyXmlPath);

    int get(const std::string& key, int fallback = 0) const;
    void set(const std::string& key, int value);
    // Keeps the larger of the two, for records. True if `value` was the new one.
    bool raise(const std::string& key, int value);
    void flush();

private:
    bool read();
    void importLegacy(const std::string& xmlPath);

    std::string path_;
    std::map<std::string, int> values_;
    bool dirty_ = false;
};
