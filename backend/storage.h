// storage.h
// Array-based record storage with CSV persistence.
//
// Records live in a fixed-size array (Item items_[MAX_ITEMS]). Every change
// is written to the CSV file immediately. The file is written to a temporary
// copy first and then renamed over the real file, so a crash in the middle of
// a save cannot leave a half-written data file behind.

#ifndef CAMPUS_LOST_FOUND_STORAGE_H
#define CAMPUS_LOST_FOUND_STORAGE_H

#include <string>
#include <vector>

#include "Item.h"

// Result of a storage operation. The HTTP layer maps these to status codes.
enum class StoreStatus {
    Ok,            // The operation succeeded.
    InvalidInput,  // The data failed validation.
    Full,          // The fixed array already holds MAX_ITEMS records.
    NotFound,      // No record has the requested ID.
    SaveFailed,    // The change could not be written to disk (it was rolled back).
    NotLoaded      // The file was not loaded, so changes are refused to protect it.
};

// CSV helpers. They are public so the unit tests can check them directly.

// Wraps a field in double quotes when needed (it contains a comma, a quote,
// or a line break). Quotes inside the field are doubled ("" means one quote).
std::string csvEscapeField(const std::string& field);

// Splits one CSV line into fields. Returns false if the line is malformed,
// for example when a quoted field is never closed.
bool csvParseLine(const std::string& line, std::vector<std::string>& fields);

class ItemStore {
public:
    explicit ItemStore(const std::string& filePath);

    // Loads records from the CSV file.
    // - If the file does not exist, it is created with a header row.
    // - Malformed or invalid rows are skipped, but kept in the file unchanged.
    // - If the header row is wrong, loading fails and nothing is changed.
    // Returns false and sets message on a storage failure.
    bool load(std::string& message);

    bool isLoaded() const;
    int count() const;
    int skippedLineCount() const;
    const std::string& filePath() const;

    // Copies the record with this ID into out. Returns false if not found.
    bool findById(int id, Item& out) const;

    // Validates and stores a new record. The new ID is written into item.
    // problems receives validation messages or a storage message on failure.
    StoreStatus add(Item& item, const std::string& today, std::vector<std::string>& problems);

    // Changes the status of one record and saves the change.
    StoreStatus updateStatus(int id, const std::string& newStatus, std::string& message);

    // Returns the records that match all the given filters.
    // An empty filter means "do not filter on this field".
    // keyword is matched case-insensitively against name and description.
    std::vector<Item> search(const std::string& keyword, const std::string& category,
                             const std::string& type, const std::string& status) const;

private:
    // Index of the record with this ID in items_, or -1 if none exists.
    int indexOfId(int id) const;

    // Writes header, records, and preserved malformed lines to disk.
    bool saveToDisk(std::string& message) const;

    std::string filePath_;

    // True when DATABASE_URL is configured; otherwise use CSV storage.
    bool databaseMode_ = false;

    Item items_[MAX_ITEMS];
    
    int itemCount_ = 0;              // How many slots of items_ are in use.
    int nextId_ = 1;                 // The next unused ID.
    bool loaded_ = false;            // True only after a successful load().
    std::vector<std::string> skippedLines_;  // Malformed lines kept verbatim.
};

#endif  // CAMPUS_LOST_FOUND_STORAGE_H
