// test_backend.cpp
// Automated unit tests for the C++ backend core (validation, CSV, storage).
// No network access is needed. Each test that touches files uses a temporary
// folder that is removed afterwards.
//
// Build and run:
//   cmake --build build --target backend_tests
//   ./build/backend_tests

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "Item.h"
#include "static_files.h"
#include "storage.h"
#include "validation.h"

namespace fs = std::filesystem;

namespace {

int passedCount = 0;
int failedCount = 0;

// Records one check. Failures are printed with their source line number.
void check(bool condition, const std::string& description, int line) {
    if (condition) {
        ++passedCount;
    } else {
        ++failedCount;
        std::cerr << "  FAIL (line " << line << "): " << description << "\n";
    }
}

#define CHECK(condition) check((condition), #condition, __LINE__)

// "Today" for every test. Dates are compared against this value, so the
// results do not depend on the real clock.
const std::string TODAY = "2026-11-23";

// A valid lost-item report used as a starting point for many tests.
Item makeLostWallet() {
    Item item;
    item.name = "Black wallet";
    item.category = "Wallet";
    item.description = "Leather bifold with a student card";
    item.location = "Library, 2nd floor";
    item.date = "2026-11-22";
    item.type = "Lost";
    item.status = "Active";
    item.contact = "student@example.edu";
    return item;
}

// A valid found-item report.
Item makeFoundKeys() {
    Item item;
    item.name = "Keys on a red lanyard";
    item.category = "Keys";
    item.description = "Three keys and a blue fob";
    item.location = "Room 204";
    item.date = "2026-11-21";
    item.type = "Found";
    item.status = "Active";
    item.contact = "finder@example.edu";
    return item;
}

// Creates an empty, clean temporary folder for one test.
fs::path freshTempDir(const std::string& name) {
    fs::path dir = fs::temp_directory_path() / ("lf_backend_test_" + name);
    std::error_code ignored;
    fs::remove_all(dir, ignored);
    fs::create_directories(dir);
    return dir;
}

std::string readWholeFile(const fs::path& path) {
    std::ifstream in(path);
    std::stringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

void writeWholeFile(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::trunc);
    out << text;
}

// True if a message list contains exactly one entry equal to expected.
bool onlyMessage(const std::vector<std::string>& messages, const std::string& expected) {
    return messages.size() == 1 && messages[0] == expected;
}

// ---------------------------------------------------------------------------
// Helper functions in Item.cpp
// ---------------------------------------------------------------------------

void testHelpers() {
    CHECK(trimText("  a b \t") == "a b");
    CHECK(trimText("   ") == "");
    CHECK(containsIgnoreCase("Black Wallet", "WALLET"));
    CHECK(containsIgnoreCase("abc", ""));
    CHECK(!containsIgnoreCase("abc", "abcd"));
    CHECK(isValidType("Lost") && isValidType("Found"));
    CHECK(!isValidType("lost") && !isValidType("Stolen"));
    CHECK(isValidStatus("Active") && isValidStatus("Returned") && isValidStatus("Closed"));
    CHECK(!isValidStatus("Pending"));
    CHECK(isValidCategory("Electronics") && !isValidCategory("Unicorn"));
}

// Cyrillic case folding (Item.cpp: foldCase, containsIgnoreCase).
void testCyrillicCaseFolding() {
    // Russian capitals and lowercase letters, including Ё.
    CHECK(foldCase("Кошелёк ЧЁРНЫЙ") == "кошелёк чёрный");
    CHECK(foldCase("АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ") == "абвгдеёжзийклмнопрстуфхцчшщъыьэюя");
    CHECK(foldCase("ёлка Ёлка") == "ёлка ёлка");

    // Uzbek Cyrillic letters: Ў, Ғ, Қ and Ҳ, and their lowercase forms.
    CHECK(foldCase("ЎҚИТУВЧИ") == "ўқитувчи");
    CHECK(foldCase("ҒИЛОФ ҚАЛАМ ҲАВО") == "ғилоф қалам ҳаво");

    // English and other characters are not changed except for ASCII letters.
    CHECK(foldCase("Black WALLET 42!") == "black wallet 42!");
    CHECK(foldCase("") == "");

    // Matching works in both directions, and for part of a word.
    CHECK(containsIgnoreCase("Кошелёк чёрный", "кошелёк"));
    CHECK(containsIgnoreCase("кошелёк чёрный", "КОШЕЛЁК"));
    CHECK(containsIgnoreCase("Кошелёк", "ОШЕЛЁ"));
    CHECK(containsIgnoreCase("Ёлка", "ёлка"));
    CHECK(containsIgnoreCase("ёлка", "Ёлка"));
    CHECK(containsIgnoreCase("Қалам", "қалам"));
    CHECK(containsIgnoreCase("ғилоф", "ҒИЛОФ"));
    CHECK(containsIgnoreCase("Ҳаво", "ҳаво"));
    CHECK(containsIgnoreCase("Ўқитувчи", "ўқитувчи"));
    CHECK(containsIgnoreCase("Black Wallet Кошелёк", "кошелёк"));
    CHECK(containsIgnoreCase("Black Wallet Кошелёк", "black"));

    // Different words still do not match.
    CHECK(!containsIgnoreCase("Кошелёк", "мешок"));
    CHECK(!containsIgnoreCase("Кошелёк", "кошелек"));   // ё and е are different letters
    CHECK(!containsIgnoreCase("Қалам", "калам"));        // Қ is not К

    // Matches must start and end on whole characters.
    CHECK(!containsIgnoreCase("ёлка", "\xD1"));          // first byte of ё only
    CHECK(!containsIgnoreCase("ёлка", "\x91"));          // second byte of ё only

    // Letters outside the supported set are not folded. This is the documented limit.
    CHECK(foldCase("Ә") == "Ә");                         // Ә (U+04D8) is not in the set
    CHECK(!containsIgnoreCase("Әл", "ә"));

    // Invalid UTF-8 is copied unchanged and does not crash.
    CHECK(foldCase("\xD0") == "\xD0");
    CHECK(containsIgnoreCase("abc\xB0" "def", "DEF"));   // normal text around a stray byte still matches
    CHECK(!containsIgnoreCase("abc\xB0", "\xB0"));       // a stray continuation byte never starts a match
    CHECK(!containsIgnoreCase("abc", "\xD0"));
}

// Keyword search over stored Cyrillic records (storage.cpp: search).
void testCyrillicSearchInStore() {
    fs::path dir = freshTempDir("cyrillic_search");
    ItemStore store((dir / "items.csv").string());
    std::string message;
    CHECK(store.load(message));

    std::vector<std::string> problems;
    Item wallet = makeLostWallet();
    wallet.name = "Кошелёк чёрный";
    wallet.description = "Кожаный, с читательским билетом";
    CHECK(store.add(wallet, TODAY, problems) == StoreStatus::Ok);

    Item book = makeFoundKeys();
    book.name = "Қалам ва ҳужжат";
    book.description = "Ўқув дафтари ва ғилоф";
    book.type = "Found";
    CHECK(store.add(book, TODAY, problems) == StoreStatus::Ok);

    CHECK(store.search("Кошелёк", "", "", "").size() == 1);
    CHECK(store.search("кошелёк", "", "", "").size() == 1);
    CHECK(store.search("КОШЕЛЁК", "", "", "").size() == 1);
    CHECK(store.search("кошелёк", "", "Lost", "").size() == 1);
    CHECK(store.search("кошелёк", "", "Found", "").empty());
    CHECK(store.search("қалам", "", "", "").size() == 1);
    CHECK(store.search("ЎҚУВ", "", "", "").size() == 1);
    CHECK(store.search("ғилоф", "", "", "").size() == 1);
    CHECK(store.search("мешок", "", "", "").empty());

    // The location is still not searched (unchanged behaviour).
    CHECK(store.search("Library", "", "", "").size() == 0);
}

// ---------------------------------------------------------------------------
// Validation rules (validation.cpp)
// ---------------------------------------------------------------------------

void testValidationAcceptsValidItems() {
    CHECK(validateItem(makeLostWallet(), TODAY).empty());
    CHECK(validateItem(makeFoundKeys(), TODAY).empty());
}

void testRequiredTextFields() {
    Item item = makeLostWallet();
    item.name = "";
    CHECK(onlyMessage(validateItem(item, TODAY), "Name is required."));

    item = makeLostWallet();
    item.description = "   ";  // whitespace only counts as empty
    CHECK(onlyMessage(validateItem(item, TODAY), "Description is required."));

    item = makeLostWallet();
    item.location = "";
    CHECK(onlyMessage(validateItem(item, TODAY), "Location is required."));

    item = makeLostWallet();
    item.contact = "";
    CHECK(onlyMessage(validateItem(item, TODAY), "Contact information is required."));

    item = makeLostWallet();
    item.category = "";
    CHECK(onlyMessage(validateItem(item, TODAY), "Category is required."));
}

void testCategoryMustBeAllowed() {
    Item item = makeLostWallet();
    item.category = "Unicorn";
    CHECK(onlyMessage(validateItem(item, TODAY), "Category must be one of the listed categories."));
}

void testDateFormatRules() {
    Item item = makeLostWallet();

    item.date = "";
    CHECK(onlyMessage(validateItem(item, TODAY), "Date is required."));

    const std::vector<std::string> badFormats = {"2026/11/22", "22-11-2026", "2026-1-5",
                                                 "2026-11-22 ", "abcd-ef-gh", "20261122"};
    for (const std::string& text : badFormats) {
        item.date = text;
        CHECK(onlyMessage(validateItem(item, TODAY), "Date must use the format YYYY-MM-DD."));
    }
}

void testImpossibleDates() {
    Item item = makeLostWallet();

    const std::vector<std::string> impossible = {"2026-02-30", "2025-02-29", "2100-02-29",
                                                 "2026-13-01", "2026-00-10", "2026-04-31"};
    for (const std::string& text : impossible) {
        item.date = text;
        CHECK(onlyMessage(validateItem(item, TODAY),
                          "Date " + text + " is not a real calendar date."));
    }

    // Leap days that really exist.
    item.date = "2024-02-29";
    CHECK(validateItem(item, TODAY).empty());
    item.date = "2000-02-29";
    CHECK(validateItem(item, TODAY).empty());
}

void testFutureDatesAndTodayAreRules() {
    Item item = makeLostWallet();

    item.date = TODAY;  // today is allowed
    CHECK(validateItem(item, TODAY).empty());

    item.date = "2026-11-24";  // tomorrow is not allowed
    CHECK(onlyMessage(validateItem(item, TODAY), "Date cannot be in the future."));

    // An empty "today" skips the future check (used when loading old records).
    CHECK(validateItem(item, "").empty());
}

void testTypeAndStatusRules() {
    Item item = makeLostWallet();

    item.type = "lost";  // case matters
    CHECK(onlyMessage(validateItem(item, TODAY), "Type must be either Lost or Found."));

    item = makeLostWallet();
    item.status = "Pending";
    CHECK(onlyMessage(validateItem(item, TODAY),
                      "Status must be Active, Returned, or Closed."));
}

void testLengthAndLineLimits() {
    Item item = makeLostWallet();

    item.name = std::string(MAX_NAME_LENGTH, 'a');  // exactly at the limit is fine
    CHECK(validateItem(item, TODAY).empty());

    item.name = std::string(MAX_NAME_LENGTH + 1, 'a');
    CHECK(onlyMessage(validateItem(item, TODAY), "Name must be 80 characters or fewer."));

    item = makeLostWallet();
    item.description = std::string(MAX_DESCRIPTION_LENGTH + 1, 'x');
    CHECK(onlyMessage(validateItem(item, TODAY),
                      "Description must be 500 characters or fewer."));

    item = makeLostWallet();
    item.location = "Library\nsecond floor";  // line breaks are not allowed
    CHECK(onlyMessage(validateItem(item, TODAY), "Location must be a single line of text."));
}

// Repeats a piece of text n times. Used to build long Cyrillic and emoji values.
std::string repeatText(const std::string& piece, std::size_t n) {
    std::string out;
    for (std::size_t i = 0; i < n; ++i) {
        out += piece;
    }
    return out;
}

// Length measurement (validation.cpp: utf8TextLength), in UTF-16 code units.
void testUtf8TextLength() {
    std::size_t length = 0;

    // One unit per letter for Latin, Russian, and Uzbek Cyrillic.
    CHECK(utf8TextLength("Wallet", length) && length == 6);
    CHECK(utf8TextLength("Кошелёк", length) && length == 7);
    CHECK(utf8TextLength("Қалам ва ҳужжат", length) && length == 15);
    CHECK(utf8TextLength("Wallet кошелёк", length) && length == 14);
    CHECK(utf8TextLength("", length) && length == 0);

    // Characters above U+FFFF take two units, as in the browser (😀 is U+1F600).
    CHECK(utf8TextLength("\xF0\x9F\x98\x80", length) && length == 2);
    CHECK(utf8TextLength("a\xF0\x9F\x98\x80" "b", length) && length == 4);

    // The highest valid characters in each sequence length.
    CHECK(utf8TextLength("\xEF\xBF\xBF", length) && length == 1);    // U+FFFF
    CHECK(utf8TextLength("\xF4\x8F\xBF\xBF", length) && length == 2);  // U+10FFFF

    // Malformed text is refused, and a refused call leaves length unchanged.
    const std::string malformed[] = {
        "\x80",              // stray continuation byte
        "\xBF",              // stray continuation byte
        "\xC0\x80",          // overlong encoding of NUL
        "\xE0\x80\xAF",      // overlong three-byte form
        "\xED\xA0\x80",      // UTF-16 surrogate U+D800 encoded in UTF-8
        "\xF0\x80\x80\x80",  // overlong four-byte form
        "\xF4\x90\x80\x80",  // above U+10FFFF
        "\xF5\x80\x80\x80",  // lead byte that can never be valid
        "\xFF",              // never valid in UTF-8
        "\xD0",              // Cyrillic lead byte with its second byte missing
        "\xD0" "A",          // lead byte followed by an ASCII letter
        "\xE2\x82",          // euro sign cut short
        "\xF0\x9F\x98",      // emoji cut short
        "ok \xC3",           // text that ends inside a character
    };
    for (const std::string& bytes : malformed) {
        length = 42;
        CHECK(!utf8TextLength(bytes, length));
        CHECK(length == 42);
    }
}

void testCyrillicAndEmojiLengthLimits() {
    // Each Cyrillic letter is 2 bytes but 1 unit, so 80 letters fit a name.
    Item item = makeLostWallet();
    item.name = repeatText("ж", MAX_NAME_LENGTH);
    CHECK(item.name.size() == 160);
    CHECK(validateItem(item, TODAY).empty());
    item.name = repeatText("ж", MAX_NAME_LENGTH + 1);
    CHECK(onlyMessage(validateItem(item, TODAY), "Name must be 80 characters or fewer."));

    // Emoji: 40 emoji are 80 units (exactly the limit); 41 are over it.
    item = makeLostWallet();
    item.name = repeatText("\xF0\x9F\x98\x80", 40);
    CHECK(validateItem(item, TODAY).empty());
    item.name = repeatText("\xF0\x9F\x98\x80", 41);
    CHECK(onlyMessage(validateItem(item, TODAY), "Name must be 80 characters or fewer."));

    // Mixed English and Cyrillic: "a" plus 79 letters is 80 units; 80 letters is 81.
    item = makeLostWallet();
    item.name = "a" + repeatText("ж", 79);
    CHECK(validateItem(item, TODAY).empty());
    item.name = "a" + repeatText("ж", 80);
    CHECK(onlyMessage(validateItem(item, TODAY), "Name must be 80 characters or fewer."));

    // Uzbek letters in the description (500 units).
    item = makeLostWallet();
    item.description = repeatText("ҳ", MAX_DESCRIPTION_LENGTH);
    CHECK(validateItem(item, TODAY).empty());
    item.description = repeatText("ҳ", MAX_DESCRIPTION_LENGTH + 1);
    CHECK(onlyMessage(validateItem(item, TODAY),
                      "Description must be 500 characters or fewer."));

    // Location and contact (120 units each).
    item = makeLostWallet();
    item.location = repeatText("ё", MAX_LOCATION_LENGTH);
    CHECK(validateItem(item, TODAY).empty());
    item.location = repeatText("ё", MAX_LOCATION_LENGTH + 1);
    CHECK(onlyMessage(validateItem(item, TODAY), "Location must be 120 characters or fewer."));

    item = makeLostWallet();
    item.contact = repeatText("ж", MAX_CONTACT_LENGTH + 1);
    CHECK(onlyMessage(validateItem(item, TODAY),
                      "Contact information must be 120 characters or fewer."));
}

void testMalformedUtf8IsRejectedInEveryTextField() {
    Item item = makeLostWallet();
    item.name = "Black \xFF wallet";  // 0xFF can never appear in UTF-8
    CHECK(onlyMessage(validateItem(item, TODAY), "Name must be valid UTF-8 text."));

    item = makeLostWallet();
    item.description = "Leather \xC0\x80 bifold";  // overlong encoding
    CHECK(onlyMessage(validateItem(item, TODAY), "Description must be valid UTF-8 text."));

    item = makeLostWallet();
    item.location = "Library \xED\xA0\x80";  // encoded surrogate
    CHECK(onlyMessage(validateItem(item, TODAY), "Location must be valid UTF-8 text."));

    item = makeLostWallet();
    item.contact = "student\xE2\x82";  // cut-off character
    CHECK(onlyMessage(validateItem(item, TODAY),
                      "Contact information must be valid UTF-8 text."));

    // A Cyrillic letter cut after its first byte is malformed, not a short name.
    item = makeLostWallet();
    item.name = std::string("Wallet \xD0");
    CHECK(onlyMessage(validateItem(item, TODAY), "Name must be valid UTF-8 text."));

    // Malformed text that is only spaces is still "required", as before.
    item = makeLostWallet();
    item.name = " \t ";
    CHECK(onlyMessage(validateItem(item, TODAY), "Name is required."));
}

void testMultipleProblemsAreAllReported() {
    Item item;  // every field empty
    std::vector<std::string> problems = validateItem(item, TODAY);
    // Name, category, description, location, date, type, status, contact.
    CHECK(problems.size() == 8);
}

// ---------------------------------------------------------------------------
// CSV helpers (storage.cpp)
// ---------------------------------------------------------------------------

void testCsvEscaping() {
    CHECK(csvEscapeField("plain") == "plain");
    CHECK(csvEscapeField("a,b") == "\"a,b\"");
    CHECK(csvEscapeField("say \"hi\"") == "\"say \"\"hi\"\"\"");
}

void testCsvParsing() {
    std::vector<std::string> fields;

    CHECK(csvParseLine("a,\"b,c\",d", fields) && fields.size() == 3 && fields[1] == "b,c");
    CHECK(csvParseLine("a,,c", fields) && fields.size() == 3 && fields[1].empty());
    CHECK(csvParseLine("\"\"", fields) && fields.size() == 1 && fields[0].empty());
    CHECK(csvParseLine("\"say \"\"hi\"\"\"", fields) && fields.size() == 1 &&
          fields[0] == "say \"hi\"");

    // Malformed lines are rejected.
    CHECK(!csvParseLine("a,\"bc", fields));        // never closed
    CHECK(!csvParseLine("ab\"c", fields));         // quote in the middle of a field
    CHECK(!csvParseLine("\"ab\"cd", fields));      // text after a closing quote
}

void testCsvRoundTrip() {
    // Text with commas and quotes must survive writing and reading back.
    std::vector<std::string> original = {"7", "Blue, red \"bag\"", "Bag", "", "Hall A"};
    std::string line;
    for (std::size_t i = 0; i < original.size(); ++i) {
        if (i > 0) {
            line += ',';
        }
        line += csvEscapeField(original[i]);
    }
    std::vector<std::string> parsed;
    CHECK(csvParseLine(line, parsed));
    CHECK(parsed == original);
}

// ---------------------------------------------------------------------------
// Storage (storage.cpp)
// ---------------------------------------------------------------------------

void testLoadCreatesMissingFileAndFolder() {
    fs::path dir = freshTempDir("create");
    fs::path file = dir / "nested" / "items.csv";

    ItemStore store(file.string());
    std::string message;
    CHECK(store.load(message));
    CHECK(store.isLoaded());
    CHECK(store.count() == 0);
    CHECK(fs::exists(file));
    CHECK(readWholeFile(file) == "id,name,category,description,location,date,type,status,contact\n");

    fs::remove_all(dir);
}

void testAddSearchFilterAndUpdate() {
    fs::path dir = freshTempDir("crud");
    ItemStore store((dir / "items.csv").string());
    std::string message;
    CHECK(store.load(message));

    Item lost = makeLostWallet();
    std::vector<std::string> problems;
    CHECK(store.add(lost, TODAY, problems) == StoreStatus::Ok);
    CHECK(lost.id == 1);

    Item found = makeFoundKeys();
    CHECK(store.add(found, TODAY, problems) == StoreStatus::Ok);
    CHECK(found.id == 2);
    CHECK(store.count() == 2);

    // Search: case-insensitive, name and description.
    CHECK(store.search("WALLET", "", "", "").size() == 1);
    CHECK(store.search("blue fob", "", "", "").size() == 1);   // description match
    CHECK(store.search("nothing matches this", "", "", "").empty());
    CHECK(store.search("", "", "", "").size() == 2);           // empty keyword = all

    // Filters.
    CHECK(store.search("", "", "Found", "").size() == 1);
    CHECK(store.search("", "Keys", "", "").size() == 1);
    CHECK(store.search("", "", "", "Active").size() == 2);
    CHECK(store.search("", "Keys", "Lost", "").empty());
    CHECK(store.search("wallet", "Wallet", "Lost", "Active").size() == 1);

    // Retrieval by ID.
    Item fetched;
    CHECK(store.findById(2, fetched) && fetched.name == "Keys on a red lanyard");
    CHECK(!store.findById(99, fetched));

    // Status updates.
    CHECK(store.updateStatus(1, "Returned", message) == StoreStatus::Ok);
    CHECK(store.findById(1, fetched) && fetched.status == "Returned");
    CHECK(store.updateStatus(99, "Closed", message) == StoreStatus::NotFound);
    CHECK(store.updateStatus(1, "Pending", message) == StoreStatus::InvalidInput);
    CHECK(store.search("", "", "", "Returned").size() == 1);

    fs::remove_all(dir);
}

void testInvalidInputIsRejectedAndNotStored() {
    fs::path dir = freshTempDir("invalid");
    fs::path file = dir / "items.csv";
    ItemStore store(file.string());
    std::string message;
    CHECK(store.load(message));

    std::string before = readWholeFile(file);

    Item bad = makeLostWallet();
    bad.date = "2026-02-30";
    std::vector<std::string> problems;
    CHECK(store.add(bad, TODAY, problems) == StoreStatus::InvalidInput);
    CHECK(onlyMessage(problems, "Date 2026-02-30 is not a real calendar date."));
    CHECK(store.count() == 0);
    CHECK(readWholeFile(file) == before);  // file unchanged

    Item future = makeLostWallet();
    future.date = "2026-11-24";
    CHECK(store.add(future, TODAY, problems) == StoreStatus::InvalidInput);
    CHECK(store.count() == 0);

    fs::remove_all(dir);
}

void testRecordsSurviveRestart() {
    fs::path dir = freshTempDir("restart");
    fs::path file = dir / "items.csv";
    std::string message;
    std::vector<std::string> problems;

    {
        ItemStore first(file.string());
        CHECK(first.load(message));
        Item lost = makeLostWallet();
        CHECK(first.add(lost, TODAY, problems) == StoreStatus::Ok);
        Item found = makeFoundKeys();
        CHECK(first.add(found, TODAY, problems) == StoreStatus::Ok);
        CHECK(first.updateStatus(2, "Closed", message) == StoreStatus::Ok);
    }

    // A new store object reads the same file, like a restarted server would.
    ItemStore second(file.string());
    CHECK(second.load(message));
    CHECK(second.count() == 2);

    Item restored;
    CHECK(second.findById(1, restored) && restored.name == "Black wallet");
    CHECK(second.findById(2, restored) && restored.status == "Closed");

    // IDs continue after the highest saved ID and are never reused.
    Item another = makeLostWallet();
    CHECK(second.add(another, TODAY, problems) == StoreStatus::Ok);
    CHECK(another.id == 3);

    fs::remove_all(dir);
}

void testCsvSpecialCharactersAreStoredSafely() {
    fs::path dir = freshTempDir("special");
    fs::path file = dir / "items.csv";
    std::string message;
    std::vector<std::string> problems;

    ItemStore writer(file.string());
    CHECK(writer.load(message));
    Item tricky = makeLostWallet();
    tricky.description = "Has a comma, and a \"quoted\" word";
    CHECK(writer.add(tricky, TODAY, problems) == StoreStatus::Ok);

    ItemStore reader(file.string());
    CHECK(reader.load(message));
    Item restored;
    CHECK(reader.findById(1, restored));
    CHECK(restored.description == "Has a comma, and a \"quoted\" word");

    fs::remove_all(dir);
}

void testCapacityLimit() {
    fs::path dir = freshTempDir("capacity");
    ItemStore store((dir / "items.csv").string());
    std::string message;
    CHECK(store.load(message));

    std::vector<std::string> problems;
    bool allAccepted = true;
    for (int i = 0; i < MAX_ITEMS; ++i) {
        Item item = makeLostWallet();
        if (store.add(item, TODAY, problems) != StoreStatus::Ok) {
            allAccepted = false;
        }
    }
    CHECK(allAccepted);
    CHECK(store.count() == MAX_ITEMS);

    Item overflow = makeLostWallet();
    CHECK(store.add(overflow, TODAY, problems) == StoreStatus::Full);
    CHECK(store.count() == MAX_ITEMS);

    // The full array still loads back correctly.
    ItemStore reloaded((dir / "items.csv").string());
    CHECK(reloaded.load(message));
    CHECK(reloaded.count() == MAX_ITEMS);

    fs::remove_all(dir);
}

void testWrongHeaderStopsLoadingWithoutChangingFile() {
    fs::path dir = freshTempDir("badheader");
    fs::path file = dir / "items.csv";
    const std::string original = "name,other\n1,Something\n";
    writeWholeFile(file, original);

    ItemStore store(file.string());
    std::string message;
    CHECK(!store.load(message));
    CHECK(!store.isLoaded());
    CHECK(message.find("unexpected header") != std::string::npos);
    CHECK(readWholeFile(file) == original);  // nothing was overwritten

    // A store that failed to load refuses to change the file.
    Item item = makeLostWallet();
    std::vector<std::string> problems;
    CHECK(store.add(item, TODAY, problems) == StoreStatus::NotLoaded);
    CHECK(readWholeFile(file) == original);

    fs::remove_all(dir);
}

void testMalformedRowsAreSkippedAndPreserved() {
    fs::path dir = freshTempDir("malformed");
    fs::path file = dir / "items.csv";

    const std::string goodRow = "5,Good item,Keys,Desc,Hall,2026-11-20,Found,Active,a@b.c";
    const std::string tooFewColumns = "6,Short,Keys,Desc,Hall,2026-11-20,Found,Active";
    const std::string badDate = "7,Bad date,Keys,Desc,Hall,2026-02-30,Found,Active,a@b.c";
    const std::string duplicateId = "5,Copy of five,Keys,Desc,Hall,2026-11-20,Found,Active,a@b.c";
    const std::string unclosedQuote = "8,\"Unclosed,Keys,Desc,Hall,2026-11-20,Found,Active,a@b.c";
    const std::string notANumber = "x,Bad id,Keys,Desc,Hall,2026-11-20,Found,Active,a@b.c";

    std::string content = "id,name,category,description,location,date,type,status,contact\n" +
                          goodRow + "\n" + tooFewColumns + "\n" + badDate + "\n" +
                          duplicateId + "\n" + unclosedQuote + "\n" + notANumber + "\n";
    writeWholeFile(file, content);

    ItemStore store(file.string());
    std::string message;
    CHECK(store.load(message));
    CHECK(store.count() == 1);                 // only the good row is loaded
    CHECK(store.skippedLineCount() == 5);

    // Saving a new record keeps the skipped lines instead of deleting them.
    std::vector<std::string> problems;
    Item item = makeLostWallet();
    CHECK(store.add(item, TODAY, problems) == StoreStatus::Ok);
    CHECK(item.id == 6);                       // continues after the highest good ID

    std::string saved = readWholeFile(file);
    CHECK(saved.find(tooFewColumns) != std::string::npos);
    CHECK(saved.find(badDate) != std::string::npos);
    CHECK(saved.find(duplicateId) != std::string::npos);
    CHECK(saved.find(unclosedQuote) != std::string::npos);
    CHECK(saved.find(notANumber) != std::string::npos);

    fs::remove_all(dir);
}

void testMalformedUtf8RowIsSkippedAndPreserved() {
    fs::path dir = freshTempDir("badutf8row");
    fs::path file = dir / "items.csv";

    const std::string goodRow = "5,Good item,Keys,Desc,Hall,2026-11-20,Found,Active,a@b.c";
    // A name with a byte (0xFF) that cannot appear in UTF-8.
    const std::string badRow = std::string("6,Bad \xFF name,Keys,Desc,Hall,2026-11-20,Found,Active,a@b.c");
    writeWholeFile(file, "id,name,category,description,location,date,type,status,contact\n" +
                             goodRow + "\n" + badRow + "\n");

    ItemStore store(file.string());
    std::string message;
    CHECK(store.load(message));
    CHECK(store.count() == 1);
    CHECK(store.skippedLineCount() == 1);

    // The malformed row is kept byte for byte when the file is rewritten.
    std::vector<std::string> problems;
    Item item = makeLostWallet();
    CHECK(store.add(item, TODAY, problems) == StoreStatus::Ok);
    CHECK(readWholeFile(file).find(badRow) != std::string::npos);

    fs::remove_all(dir);
}

void testFutureDatedRecordOnDiskStillLoads() {
    fs::path dir = freshTempDir("futureload");
    fs::path file = dir / "items.csv";
    writeWholeFile(file, "id,name,category,description,location,date,type,status,contact\n"
                         "1,Item,Keys,Desc,Hall,2030-01-01,Found,Active,a@b.c\n");

    ItemStore store(file.string());
    std::string message;
    CHECK(store.load(message));
    CHECK(store.count() == 1);
    CHECK(store.skippedLineCount() == 0);

    fs::remove_all(dir);
}

void testEmptyFileIsInitialized() {
    fs::path dir = freshTempDir("emptyfile");
    fs::path file = dir / "items.csv";
    writeWholeFile(file, "");

    ItemStore store(file.string());
    std::string message;
    CHECK(store.load(message));
    CHECK(readWholeFile(file) == "id,name,category,description,location,date,type,status,contact\n");

    fs::remove_all(dir);
}

void testSaveFailureIsReportedAndRolledBack() {
    fs::path dir = freshTempDir("savefail");
    ItemStore store((dir / "items.csv").string());
    std::string message;
    CHECK(store.load(message));

    std::vector<std::string> problems;
    Item first = makeLostWallet();
    CHECK(store.add(first, TODAY, problems) == StoreStatus::Ok);

    // Remove the folder so the next save cannot write its temporary file.
    fs::remove_all(dir);

    Item second = makeFoundKeys();
    CHECK(store.add(second, TODAY, problems) == StoreStatus::SaveFailed);
    CHECK(store.count() == 1);                          // rolled back in memory
    Item ghost;
    CHECK(!store.findById(2, ghost));
}

void testNotLoadedStoreDoesNotCreateFile() {
    fs::path dir = freshTempDir("notloaded");
    fs::path file = dir / "items.csv";
    ItemStore store(file.string());  // load() is never called

    Item item = makeLostWallet();
    std::vector<std::string> problems;
    CHECK(store.add(item, TODAY, problems) == StoreStatus::NotLoaded);
    CHECK(!fs::exists(file));

    fs::remove_all(dir);
}

// The server's "today" follows the TZ environment variable. This test sets
// TZ to Asia/Tashkent (UTC+5), checks the date and offset it reports, then
// restores the previous setting.
void testTimeZoneFromEnvironment() {
    const char* previous = std::getenv("TZ");
    std::string saved = previous ? previous : "";

    setenv("TZ", "Asia/Tashkent", 1);
    tzset();

    std::time_t now = std::time(nullptr);
    std::time_t shifted = now + 5 * 3600;
    std::tm tashkent{};
    gmtime_r(&shifted, &tashkent);
    char expected[11] = {0};
    std::strftime(expected, sizeof(expected), "%Y-%m-%d", &tashkent);

    CHECK(todayIsoDate() == std::string(expected));
    CHECK(serverTimeZoneDescription().find("+0500") != std::string::npos);
    CHECK(validateItem(Item{0, "A", "Keys", "B", "C", todayIsoDate(), "Lost", "Active", "x"},
                       todayIsoDate()).empty());

    // A date one day after "today" in Tashkent must be rejected as a future date.
    std::time_t tomorrow = shifted + 24 * 3600;
    std::tm next{};
    gmtime_r(&tomorrow, &next);
    char nextDate[11] = {0};
    std::strftime(nextDate, sizeof(nextDate), "%Y-%m-%d", &next);
    CHECK(!validateItem(Item{0, "A", "Keys", "B", "C", nextDate, "Lost", "Active", "x"},
                        todayIsoDate()).empty());

    if (saved.empty()) {
        unsetenv("TZ");
    } else {
        setenv("TZ", saved.c_str(), 1);
    }
    tzset();
}

// Website file rules: only regular files inside the frontend folder, never through a symbolic link.
void testStaticFileRules() {
    fs::path base = fs::temp_directory_path() / ("lf-static-test-" + std::to_string(std::time(nullptr)));
    fs::path root = base / "frontend";
    fs::path outside = base / "outside";
    fs::create_directories(root / "css");
    fs::create_directories(outside);
    writeWholeFile(root / "index.html", "home");
    writeWholeFile(root / "css" / "site.css", "body{}");
    writeWholeFile(outside / "secret.txt", "SECRET");
    fs::create_directory_symlink(outside, root / "linkdir");
    fs::create_symlink(outside / "secret.txt", root / "linkfile.txt");

    fs::path file;
    CHECK(resolveStaticPath(root, "/", file) && file == root / "index.html");
    CHECK(resolveStaticPath(root, "/css/site.css", file) && file == root / "css" / "site.css");
    CHECK(resolveStaticPath(root, "//css//site.css", file));
    CHECK(!resolveStaticPath(root, "/../outside/secret.txt", file));
    CHECK(!resolveStaticPath(root, "/css/../../outside/secret.txt", file));
    CHECK(!resolveStaticPath(root, "/./index.html", file));
    CHECK(!resolveStaticPath(root, "/..\\outside\\secret.txt", file));
    CHECK(!resolveStaticPath(root, std::string("/index.html\0.txt", 17), file));
    CHECK(!resolveStaticPath(root, "index.html", file));
    CHECK(!resolveStaticPath(root, "/linkfile.txt", file));
    CHECK(!resolveStaticPath(root, "/linkdir/secret.txt", file));
    CHECK(!resolveStaticPath(root, "/css", file));
    CHECK(!resolveStaticPath(root, "/missing.html", file));

    CHECK(findSymlinks(root) == std::vector<std::string>({"linkdir", "linkfile.txt"}));
    CHECK(findSymlinks(root / "css").empty());
    CHECK(contentTypeFor("style.css") == "text/css; charset=utf-8");
    CHECK(contentTypeFor("font.woff2") == "font/woff2");
    CHECK(contentTypeFor("unknown.bin") == "application/octet-stream");

    fs::remove_all(base);
}

}  // namespace

int main() {
    std::cout << "Running backend unit tests...\n";

    testHelpers();
    testCyrillicCaseFolding();
    testCyrillicSearchInStore();
    testValidationAcceptsValidItems();
    testRequiredTextFields();
    testCategoryMustBeAllowed();
    testDateFormatRules();
    testImpossibleDates();
    testFutureDatesAndTodayAreRules();
    testTypeAndStatusRules();
    testLengthAndLineLimits();
    testUtf8TextLength();
    testCyrillicAndEmojiLengthLimits();
    testMalformedUtf8IsRejectedInEveryTextField();
    testMultipleProblemsAreAllReported();
    testCsvEscaping();
    testCsvParsing();
    testCsvRoundTrip();
    testLoadCreatesMissingFileAndFolder();
    testAddSearchFilterAndUpdate();
    testInvalidInputIsRejectedAndNotStored();
    testRecordsSurviveRestart();
    testCsvSpecialCharactersAreStoredSafely();
    testCapacityLimit();
    testWrongHeaderStopsLoadingWithoutChangingFile();
    testMalformedRowsAreSkippedAndPreserved();
    testMalformedUtf8RowIsSkippedAndPreserved();
    testFutureDatedRecordOnDiskStillLoads();
    testEmptyFileIsInitialized();
    testSaveFailureIsReportedAndRolledBack();
    testNotLoadedStoreDoesNotCreateFile();
    testTimeZoneFromEnvironment();
    testStaticFileRules();

    std::cout << "Checks passed: " << passedCount << "\n";
    std::cout << "Checks failed: " << failedCount << "\n";
    return failedCount == 0 ? 0 : 1;
}
