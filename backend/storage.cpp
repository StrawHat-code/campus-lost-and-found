// storage.cpp
// Implements CSV persistence and the record operations in storage.h.

#include "storage.h"

#include <cstdlib>
#include <libpq-fe.h>

#include <filesystem>
#include <fstream>
#include <system_error>

#include "validation.h"

namespace fs = std::filesystem;

namespace {

// First line of every data file. The column order is fixed.
const char* const CSV_HEADER =
    "id,name,category,description,location,date,type,status,contact";

// Number of columns in each record line.
const std::size_t FIELD_COUNT = 9;

// Opens a connection to the PostgreSQL database.
PGconn* connectToDatabase(std::string& message) {
    const char* databaseUrl = std::getenv("DATABASE_URL");

    if (databaseUrl == nullptr || databaseUrl[0] == '\0') {
        message = "DATABASE_URL is not configured.";
        return nullptr;
    }

    PGconn* connection = PQconnectdb(databaseUrl);

    if (PQstatus(connection) != CONNECTION_OK) {
        message = "Could not connect to PostgreSQL: ";
        message += PQerrorMessage(connection);

        PQfinish(connection);
        return nullptr;
    }

    return connection;
}

// Reads an ID from text. It must contain only digits, be 1 to 9 digits long,
// and be greater than zero.
bool parseId(const std::string& text, int& id) {
    if (text.empty() || text.size() > 9) {
        return false;
    }
    int value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10 + (c - '0');
    }
    if (value <= 0) {
        return false;
    }
    id = value;
    return true;
}

// Turns one Item into the nine text fields of a CSV row, in header order.
std::vector<std::string> itemToFields(const Item& item) {
    return {std::to_string(item.id), item.name,     item.category,
            item.description,        item.location, item.date,
            item.type,               item.status,   item.contact};
}

// Turns nine CSV fields into an Item. Returns false if the ID is not valid.
bool fieldsToItem(const std::vector<std::string>& fields, Item& item) {
    if (!parseId(fields[0], item.id)) {
        return false;
    }
    item.name = fields[1];
    item.category = fields[2];
    item.description = fields[3];
    item.location = fields[4];
    item.date = fields[5];
    item.type = fields[6];
    item.status = fields[7];
    item.contact = fields[8];
    return true;
}

// Joins fields into one CSV line, escaping each one as needed.
std::string joinCsvLine(const std::vector<std::string>& fields) {
    std::string line;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) {
            line += ',';
        }
        line += csvEscapeField(fields[i]);
    }
    return line;
}

}  // namespace

std::string csvEscapeField(const std::string& field) {
    bool needsQuotes = field.find_first_of(",\"\r\n") != std::string::npos;
    if (!needsQuotes) {
        return field;
    }

    // Wrap in quotes and double every quote inside the field.
    std::string escaped = "\"";
    for (char c : field) {
        if (c == '"') {
            escaped += "\"\"";
        } else {
            escaped += c;
        }
    }
    escaped += '"';
    return escaped;
}

bool csvParseLine(const std::string& line, std::vector<std::string>& fields) {
    fields.clear();
    std::string current;
    bool inQuotes = false;      // Currently inside a quoted field.
    bool quoteClosed = false;   // A quoted field just ended; only ',' may follow.

    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];

        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';   // "" inside quotes means one quote.
                    ++i;
                } else {
                    inQuotes = false; // Closing quote.
                    quoteClosed = true;
                }
            } else {
                current += c;
            }
        } else if (c == '"') {
            // A quote may only start a field, never appear in the middle.
            if (!current.empty() || quoteClosed) {
                return false;
            }
            inQuotes = true;
        } else if (c == ',') {
            fields.push_back(current);
            current.clear();
            quoteClosed = false;
        } else {
            if (quoteClosed) {
                return false;  // Text after a closing quote, e.g. "abc"def
            }
            current += c;
        }
    }

    if (inQuotes) {
        return false;  // The quoted field was never closed.
    }
    fields.push_back(current);
    return true;
}

ItemStore::ItemStore(const std::string& filePath) : filePath_(filePath) {
    const char* databaseUrl = std::getenv("DATABASE_URL");
    databaseMode_ = databaseUrl != nullptr && databaseUrl[0] != '\0';
}

bool ItemStore::load(std::string& message) {
    loaded_ = false;
    itemCount_ = 0;
    nextId_ = 1;
    skippedLines_.clear();
    
    
    // Online mode: load records from Supabase PostgreSQL.
    if (databaseMode_) {
        PGconn* connection = connectToDatabase(message);

        if (connection == nullptr) {
            return false;
        }

        PGresult* result = PQexec(
            connection,
            "SELECT id, name, category, description, location, "
            "\"date\", report_type, status, contact "
            "FROM public.items ORDER BY id"
        );

        if (PQresultStatus(result) != PGRES_TUPLES_OK) {
            message = "Could not load records from PostgreSQL: ";
            message += PQerrorMessage(connection);

            PQclear(result);
            PQfinish(connection);
            return false;
        }

        int rows = PQntuples(result);

        if (rows > MAX_ITEMS) {
            message = "The database contains more than the maximum of "
                      + std::to_string(MAX_ITEMS) + " records.";

            PQclear(result);
            PQfinish(connection);
            return false;
        }

        for (int row = 0; row < rows; ++row) {
            bool hasNull = false;

            for (int column = 0; column < 9; ++column) {
                if (PQgetisnull(result, row, column)) {
                    hasNull = true;
                    break;
                }
            }

            if (hasNull) {
                message = "A database record contains a missing field.";

                PQclear(result);
                PQfinish(connection);
                return false;
            }

            Item item;

            std::string idText = PQgetvalue(result, row, 0);

            if (!parseId(idText, item.id)) {
                message = "A database record has an invalid ID.";

                PQclear(result);
                PQfinish(connection);
                return false;
            }

            item.name = PQgetvalue(result, row, 1);
            item.category = PQgetvalue(result, row, 2);
            item.description = PQgetvalue(result, row, 3);
            item.location = PQgetvalue(result, row, 4);
            item.date = PQgetvalue(result, row, 5);
            item.type = PQgetvalue(result, row, 6);
            item.status = PQgetvalue(result, row, 7);
            item.contact = PQgetvalue(result, row, 8);

            if (!validateItem(item, "").empty()) {
                message = "A database record failed item validation.";

                PQclear(result);
                PQfinish(connection);
                return false;
            }

            items_[itemCount_] = item;
            ++itemCount_;

            if (item.id >= nextId_) {
                nextId_ = item.id + 1;
            }
        }

        PQclear(result);
        PQfinish(connection);

        loaded_ = true;
        message = "Records loaded from PostgreSQL.";
        return true;
    }


    fs::path path(filePath_);
    std::error_code ec;

    // A missing file is created with just a header row.
    if (!fs::exists(path, ec)) {
        if (path.has_parent_path()) {
            fs::create_directories(path.parent_path(), ec);
            if (ec) {
                message = "Could not create the data folder: " + ec.message();
                return false;
            }
        }
        if (!saveToDisk(message)) {
            return false;
        }
        loaded_ = true;
        return true;
    }

    if (fs::is_directory(path, ec)) {
        message = "The storage path is a folder, not a file: " + filePath_;
        return false;
    }

    std::ifstream in(filePath_);
    if (!in) {
        message = "Could not open the storage file: " + filePath_;
        return false;
    }

    std::string header;
    if (!std::getline(in, header)) {
        // An empty file holds no records, so it is safe to write a header.
        if (!saveToDisk(message)) {
            return false;
        }
        loaded_ = true;
        return true;
    }
    if (!header.empty() && header.back() == '\r') {
        header.pop_back();
    }
    if (header != CSV_HEADER) {
        // Refuse to continue. Changing the file here could destroy data.
        message = "The storage file has an unexpected header row. The file was not changed: " +
                  filePath_;
        return false;
    }

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (trimText(line).empty()) {
            continue;  // Blank lines are ignored.
        }

        // Each row must parse, have the right number of columns, pass
        // validation (future dates allowed), and not reuse an ID.
        // Rows that fail are kept in the file unchanged.
        std::vector<std::string> fields;
        Item item;
        bool good = csvParseLine(line, fields) && fields.size() == FIELD_COUNT &&
                    fieldsToItem(fields, item) && validateItem(item, "").empty() &&
                    indexOfId(item.id) < 0 && itemCount_ < MAX_ITEMS;
        if (!good) {
            skippedLines_.push_back(line);
            continue;
        }

        items_[itemCount_] = item;
        ++itemCount_;
        if (item.id >= nextId_) {
            nextId_ = item.id + 1;
        }
    }

    loaded_ = true;
    return true;
}

bool ItemStore::isLoaded() const {
    return loaded_;
}

int ItemStore::count() const {
    return itemCount_;
}

int ItemStore::skippedLineCount() const {
    return static_cast<int>(skippedLines_.size());
}

const std::string& ItemStore::filePath() const {
    return filePath_;
}

int ItemStore::indexOfId(int id) const {
    for (int i = 0; i < itemCount_; ++i) {
        if (items_[i].id == id) {
            return i;
        }
    }
    return -1;
}

bool ItemStore::findById(int id, Item& out) const {
    int index = indexOfId(id);
    if (index < 0) {
        return false;
    }
    out = items_[index];
    return true;
}

StoreStatus ItemStore::add(Item& item, const std::string& today,
                           std::vector<std::string>& problems) {
    problems.clear();
    std::string message;

    if (!loaded_) {
        problems.push_back("Storage is not loaded, so the record was not saved.");
        return StoreStatus::NotLoaded;
    }

    problems = validateItem(item, today);
    if (!problems.empty()) {
        return StoreStatus::InvalidInput;
    }

    if (itemCount_ >= MAX_ITEMS) {
        problems.push_back("Storage is full: the maximum of " + std::to_string(MAX_ITEMS) +
                           " records has been reached.");
        return StoreStatus::Full;
    }
    
    
    // Online mode: insert the new record into PostgreSQL.
    if (databaseMode_) {
        PGconn* connection = connectToDatabase(message);

        if (connection == nullptr) {
            problems.push_back(message);
            return StoreStatus::SaveFailed;
        }

        // Start a transaction so we can undo a failed insertion.
        PGresult* beginResult = PQexec(connection, "BEGIN");

        if (PQresultStatus(beginResult) != PGRES_COMMAND_OK) {
            message = "Could not start database transaction: ";
            message += PQerrorMessage(connection);

            PQclear(beginResult);
            PQfinish(connection);
            problems.push_back(message);
            return StoreStatus::SaveFailed;
        }

        PQclear(beginResult);

        const char* values[8] = {
            item.name.c_str(),
            item.category.c_str(),
            item.description.c_str(),
            item.location.c_str(),
            item.date.c_str(),
            item.type.c_str(),
            item.status.c_str(),
            item.contact.c_str()
        };

        PGresult* result = PQexecParams(
            connection,
            "INSERT INTO public.items "
            "(name, category, description, location, date, "
            "report_type, status, contact) "
            "VALUES ($1, $2, $3, $4, $5, $6, $7, $8) "
            "RETURNING id",
            8,
            nullptr,
            values,
            nullptr,
            nullptr,
            0
        );

        if (PQresultStatus(result) != PGRES_TUPLES_OK ||
            PQntuples(result) != 1 ||
            PQgetisnull(result, 0, 0)) {

            message = "Could not insert the report into PostgreSQL: ";
            message += PQerrorMessage(connection);

            PQclear(result);
            PQexec(connection, "ROLLBACK");
            PQfinish(connection);
            problems.push_back(message);
            return StoreStatus::SaveFailed;
        }

        int newId = 0;

        if (!parseId(PQgetvalue(result, 0, 0), newId)) {
            message = "PostgreSQL returned an invalid record ID.";

            PQclear(result);
            PQexec(connection, "ROLLBACK");
            PQfinish(connection);
            problems.push_back(message);
            return StoreStatus::SaveFailed;
        }

        PQclear(result);

        PGresult* commitResult = PQexec(connection, "COMMIT");

        if (PQresultStatus(commitResult) != PGRES_COMMAND_OK) {
            message = "Could not commit the database transaction: ";
            message += PQerrorMessage(connection);

            PQclear(commitResult);
            PQexec(connection, "ROLLBACK");
            PQfinish(connection);
            problems.push_back(message);
            return StoreStatus::SaveFailed;
        }

        PQclear(commitResult);
        PQfinish(connection);

        Item stored = item;
        stored.id = newId;

        items_[itemCount_] = stored;
        ++itemCount_;

        item = stored;

        return StoreStatus::Ok;
    }


    // Store the record with its new ID, then save. If saving fails, undo
    // the change so memory matches the file.
    Item stored = item;
    stored.id = nextId_;
    items_[itemCount_] = stored;
    ++itemCount_;
    ++nextId_;

    if (!saveToDisk(message)) {
        --itemCount_;
        --nextId_;
        problems.push_back(message);
        return StoreStatus::SaveFailed;
    }

    item = stored;
    return StoreStatus::Ok;
}

StoreStatus ItemStore::updateStatus(int id, const std::string& newStatus, std::string& message) {
    if (!loaded_) {
        message = "Storage is not loaded, so the status was not changed.";
        return StoreStatus::NotLoaded;
    }
    if (!isValidStatus(newStatus)) {
        message = "Status must be Active, Returned, or Closed.";
        return StoreStatus::InvalidInput;
    }

    int index = indexOfId(id);
    if (index < 0) {
        message = "No record exists with ID " + std::to_string(id) + ".";
        return StoreStatus::NotFound;
    }
    
    
    // Online mode: update the record directly in PostgreSQL.
    if (databaseMode_) {
        PGconn* connection = connectToDatabase(message);

        if (connection == nullptr) {
            return StoreStatus::SaveFailed;
        }

        std::string idText = std::to_string(id);

        const char* values[2] = {
            newStatus.c_str(),
            idText.c_str()
        };

        PGresult* result = PQexecParams(
            connection,
            "UPDATE public.items SET status = $1 WHERE id = $2",
            2,
            nullptr,
            values,
            nullptr,
            nullptr,
            0
        );

        if (PQresultStatus(result) != PGRES_COMMAND_OK ||
            std::string(PQcmdTuples(result)) != "1") {

            message = "Could not update the record in PostgreSQL: ";
            message += PQerrorMessage(connection);

            PQclear(result);
            PQfinish(connection);
            return StoreStatus::SaveFailed;
        }

        PQclear(result);
        PQfinish(connection);

        items_[index].status = newStatus;
        message = "Record status updated successfully.";
        return StoreStatus::Ok;
    }


    std::string oldStatus = items_[index].status;
    items_[index].status = newStatus;

    if (!saveToDisk(message)) {
        items_[index].status = oldStatus;  // Roll back so memory matches disk.
        return StoreStatus::SaveFailed;
    }
    return StoreStatus::Ok;
}

std::vector<Item> ItemStore::search(const std::string& keyword, const std::string& category,
                                    const std::string& type, const std::string& status) const {
    std::vector<Item> results;

    for (int i = 0; i < itemCount_; ++i) {
        const Item& item = items_[i];

        bool matchesKeyword = containsIgnoreCase(item.name, keyword) ||
                              containsIgnoreCase(item.description, keyword);
        bool matchesCategory = category.empty() || item.category == category;
        bool matchesType = type.empty() || item.type == type;
        bool matchesStatus = status.empty() || item.status == status;

        if (matchesKeyword && matchesCategory && matchesType && matchesStatus) {
            results.push_back(item);
        }
    }
    return results;
}

bool ItemStore::saveToDisk(std::string& message) const {
    fs::path target(filePath_);
    std::string tempPath = filePath_ + ".tmp";

    std::ofstream out(tempPath, std::ios::out | std::ios::trunc);
    if (!out) {
        message = "Could not write the storage file: " + filePath_;
        return false;
    }

    out << CSV_HEADER << "\n";
    for (int i = 0; i < itemCount_; ++i) {
        out << joinCsvLine(itemToFields(items_[i])) << "\n";
    }
    // Malformed rows from the original file are written back unchanged,
    // so loading and saving never silently deletes data.
    for (const std::string& line : skippedLines_) {
        out << line << "\n";
    }
    out.flush();
    bool wroteOk = static_cast<bool>(out);
    out.close();
    if (!wroteOk || out.fail()) {
        std::error_code ignored;
        fs::remove(tempPath, ignored);
        message = "Could not finish writing the storage file: " + filePath_;
        return false;
    }

    // Replace the real file with the finished copy in one step.
    std::error_code ec;
    fs::rename(tempPath, target, ec);
    if (ec) {
        std::error_code ignored;
        fs::remove(tempPath, ignored);
        message = "Could not replace the storage file: " + ec.message();
        return false;
    }
    return true;
}
