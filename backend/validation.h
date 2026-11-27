// validation.h
// Authoritative input validation for item reports.
// The HTTP layer and the storage layer both rely on these checks, so invalid
// data cannot reach the stored file no matter which path it arrives through.

#ifndef CAMPUS_LOST_FOUND_VALIDATION_H
#define CAMPUS_LOST_FOUND_VALIDATION_H

#include <string>
#include <vector>

#include "Item.h"

// Maximum lengths. Length is counted the same way as the browser's maxlength
// attribute: in UTF-16 code units (see utf8TextLength below). Letters from
// Latin, Cyrillic, and the other scripts in the Basic Multilingual Plane count 1
// each. Characters above U+FFFF, such as most emoji, count 2 each.
const std::size_t MAX_NAME_LENGTH = 80;
const std::size_t MAX_DESCRIPTION_LENGTH = 500;
const std::size_t MAX_LOCATION_LENGTH = 120;
const std::size_t MAX_CONTACT_LENGTH = 120;

// Measures UTF-8 text in UTF-16 code units, the unit the browser's maxlength uses.
// Returns false, and leaves length unchanged, if the text is not well-formed UTF-8.
// Well-formed means: no stray continuation bytes, no truncated sequences, no
// overlong encodings (such as C0 80), no UTF-16 surrogates encoded as UTF-8
// (ED A0 80 to ED BF BF), and no code points above U+10FFFF.
bool utf8TextLength(const std::string& text, std::size_t& length);

// Checks every rule for one item.
// Returns an empty list when the item is valid. Otherwise returns one
// readable message per problem, so the frontend can show them all.
//
// todayIso is today's date as YYYY-MM-DD. Dates later than todayIso are
// rejected. If todayIso is empty, the future-date check is skipped. The
// storage loader uses that mode, so records already on disk are not rejected
// just because the clock has moved on.
std::vector<std::string> validateItem(const Item& item, const std::string& todayIso);

// True only for text in the exact form YYYY-MM-DD (for example 2026-11-23).
bool isIsoDateFormat(const std::string& text);

// True when year, month, and day form a real date (leap years included).
// Example: 2026-02-30 is not a real date, and 2024-02-29 is.
bool isRealCalendarDate(int year, int month, int day);

// Today's date on the server computer, formatted as YYYY-MM-DD.
//
// How the date is chosen: the server reads the current time and converts it to
// the server computer's local time zone. That is the zone set in the operating
// system, or the zone named by the TZ environment variable if it is set. The
// server does not assume UTC or any other fixed zone. Example for a demo:
//   TZ=Asia/Tashkent ./build/campus_lost_found_server
// serverTimeZoneDescription() reports the zone in use, and /api/meta shows both values.
std::string todayIsoDate();

// The server's time zone abbreviation and UTC offset, for example "PST -0800".
std::string serverTimeZoneDescription();

#endif  // CAMPUS_LOST_FOUND_VALIDATION_H
