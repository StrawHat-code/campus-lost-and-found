# Testing

This file records the tests that were run, what each one checked, and what the result was. It follows
PRD section 12.4. Each test is placed in one of these groups:

- **Build check**: compiling and linking commands, to show the code builds.
- **Automated test**: a program or script ran the checks. The result is a count of passed checks.
- **Integration check**: real requests across the frontend and backend boundary.
- **Manual test**: a person used the application. Manual checks were run on Linux and on macOS (see the macOS
  record at the end). Safari and real devices were not tested.

Results are recorded for two platforms: the **Linux workspace** and the **student's MacBook (macOS 26.3)**.
The Linux results are in the sections below, and the macOS results are in the macOS record at the end of this
file. Each platform was run separately, and both reached the same counts.

Date of the Linux runs: 23 November 2026 (server date in the workspace: 2026-11-23, time zone Asia/Tashkent).
The date of the macOS runs was not recorded.

## Environment

| Environment | Where it ran | Details |
|---|---|---|
| Linux workspace | Yes (Linux sections below) | Ubuntu 24.04 userland. g++ 13.3.0, clang++ 18.1.3, CMake 3.28.3, Python with Playwright 1.63.0, Google Chrome for Testing 153.0.8010.12 |
| macOS (the student's MacBook) | Yes (see the macOS record) | macOS 26.3, ARM64 Apple Silicon (Mac17,3). Apple Clang 21.0.0.21000101, CMake 4.5.1, Python 3.9.6, Playwright 1.60.0, Playwright Chromium 148.0.7778.96 |

## Summary

| Test group | Type | Tool or method | Environment | Checks | Result |
|---|---|---|---|---|---|
| C++ build, GCC | Build check | `cmake -S . -B build`, `cmake --build build` with g++ 13.3.0 | Linux | Full build | Succeeded, 0 warnings |
| C++ build, Clang with warnings as errors | Build check | Clang 18.1.3 with `-Werror` | Linux | Full build | Succeeded, 0 errors |
| Unit tests | Automated | `./build/backend_tests` | Linux | 263 | 263 passed, 0 failed |
| API tests | Automated integration | `bash tests/api_test.sh` (curl and a real server) | Linux | 146 | 146 passed, 0 failed |
| Browser tests | Automated integration | `python3 tests/browser_test.py` (Playwright and Google Chrome for Testing) | Linux | 55 | 55 passed, 0 failed |
| Visual review of screenshots | Manual | Screenshots from the browser tests were opened and looked at | Linux | 16 screenshots | Reviewed in an earlier phase; see "Manual tests" |
| macOS C++ build | Build check | `cmake -S . -B build`, `cmake --build build` with Apple Clang 21.0.0.21000101 | macOS | Full build | Succeeded (warning output not recorded) |
| macOS unit tests | Automated | `./build/backend_tests` | macOS | 263 | 263 passed |
| macOS API tests | Automated integration | `bash tests/api_test.sh` | macOS | 146 | 146 passed |
| macOS browser tests | Automated integration | `python tests/browser_test.py` with `CHROME_PATH` set to Playwright's Chromium | macOS | 55 | 55 passed |
| macOS manual checks | Manual | Startup, visual inspection, Cyrillic search, status updates, persistence after restart, responsive layout in Chrome | macOS | 6 areas | Passed |

Total automated checks passed: 263 + 146 + 55 = **464** on Linux, and the same **464** on macOS.

## Build checks

### GCC build (default compiler)

- **What was tested**: the whole project builds from a clean folder with the default compiler (g++ 13.3.0).
- **How**: `cmake -S . -B build` then `cmake --build build`. The code compiles with `-Wall -Wextra -Wpedantic`
  (set in `CMakeLists.txt`).
- **Expected**: no errors, no warnings.
- **Actual**: both steps succeeded. The build log contained 0 warnings. It produced `build/campus_lost_found_server`
  and `build/backend_tests`.
- **Passed**: yes.
- **Limitation**: this is GCC on Linux. The macOS build used Apple Clang and is recorded in the macOS record.

### Clang build with warnings as errors

- **What was tested**: the code compiles with clang and any warning fails the build.
- **How**: `CXX=clang++ cmake -S . -B <folder> -DCMAKE_CXX_FLAGS="-Werror"`, then build.
- **Expected**: no errors.
- **Actual**: succeeded with 0 warnings. `backend_tests` then passed 263 of 263 checks.
- **Passed**: yes.
- **Limitation**: Clang 18.1.3 on Linux. The `-Werror` check is not recorded for macOS. The macOS build with
  Apple Clang 21 is recorded in the macOS record, with the build result only.

## Automated unit tests

- **Tool**: `tests/test_backend.cpp`, built as `backend_tests`. It calls the C++ functions directly. It does not
  start the web server and does not need a network.
- **Command**: `./build/backend_tests`
- **Result**: `Checks passed: 263`, `Checks failed: 0`. Exit code 0.
- **Result on macOS**: 263 of 263 checks passed.

The unit tests are grouped by what they check. Each group is a function in `tests/test_backend.cpp`.

| Group (test function) | What it checks | Expected | Result |
|---|---|---|---|
| Helpers (`testHelpers`) | Trimming spaces, case-insensitive matching for English | Trimmed text, correct match and no-match results | Passed |
| Cyrillic case folding (`testCyrillicCaseFolding`) | Upper and lower case for А to Я, Ё, Ў, Ғ, Қ, Ҳ; matches both ways and for part of a word; ё is not е; Қ is not К; matches start and end on whole characters; invalid UTF-8 does not crash; an unsupported letter (Ә) is not folded | Expected results for each case (42 checks in the two Cyrillic groups) | Passed |
| Cyrillic store search (`testCyrillicSearchInStore`) | Stored records with Cyrillic names and descriptions are found with lower and upper case keywords, with Lost and Found filters, and the location is still not searched | Correct matches and no matches | Passed |
| UTF-8 length (`testUtf8TextLength`) | Length in UTF-16 code units: Latin, Cyrillic (Russian and Uzbek) and mixed text count 1 per letter; 😀 counts 2; the highest valid characters (U+FFFF, U+10FFFF) are accepted. Fourteen malformed forms are refused (stray continuation bytes, overlong forms, encoded surrogates, above U+10FFFF, truncated sequences, bytes that are never valid), and a refused call leaves the length unchanged | Expected length for each case; every malformed case returns false | Passed |
| Cyrillic and emoji length limits (`testCyrillicAndEmojiLengthLimits`) | 80 Cyrillic letters (160 bytes) is accepted as a name and 81 is refused; 40 emoji (80 units) is accepted and 41 refused; "a" plus 79 letters is accepted and "a" plus 80 is refused; 500 Uzbek letters for the description, 120 Cyrillic letters for location and for contact, each at the limit and one over | Exact messages for the over-limit cases | Passed |
| Malformed UTF-8 in every text field (`testMalformedUtf8IsRejectedInEveryTextField`) | Malformed bytes in name, description, location and contact give "must be valid UTF-8 text."; a Cyrillic letter cut after its first byte is malformed, not a short name; spaces-only text still gives "is required" | Exact single message per case | Passed |
| Malformed UTF-8 row in the CSV (`testMalformedUtf8RowIsSkippedAndPreserved`) | A row with a 0xFF byte in its name is skipped at load, kept byte for byte when the file is saved, and the good row is loaded | 1 record loaded, 1 skipped line, row bytes unchanged in the file | Passed |
| Valid items (`testValidationAcceptsValidItems`) | A complete lost item and a complete found item pass validation | No problems reported | Passed |
| Required fields (`testRequiredTextFields`) | Empty and whitespace-only name, description, location and contact are rejected | A message for each field | Passed |
| Categories (`testCategoryMustBeAllowed`) | Only the nine listed categories are accepted | Unknown category rejected | Passed |
| Date format (`testDateFormatRules`) | `YYYY-MM-DD` is required | Other formats rejected | Passed |
| Impossible dates (`testImpossibleDates`) | Dates such as `2026-02-30` and non-leap February 29 are rejected | Rejected with "not a real calendar date" | Passed |
| Future dates (`testFutureDatesAndTodayAreRules`) | Tomorrow is rejected; today is accepted | Future rejected, today allowed | Passed |
| Type and status (`testTypeAndStatusRules`) | Only `Lost`/`Found` and `Active`/`Returned`/`Closed` | Other values rejected | Passed |
| Length and line limits (`testLengthAndLineLimits`) | Text longer than its limit, and text with a line break | Rejected with a message | Passed |
| All problems reported (`testMultipleProblemsAreAllReported`) | Several bad fields give several messages | One message per problem | Passed |
| CSV escaping (`testCsvEscaping`) | Commas, quotes and line breaks get quotation marks, quotes are doubled | Correct escaped text | Passed |
| CSV parsing (`testCsvParsing`) | Quoted fields, doubled quotes, and malformed lines (for example text after a closing quote) | Malformed lines rejected | Passed |
| CSV round trip (`testCsvRoundTrip`) | Escaping then parsing gives the original text | Same text back | Passed |
| Missing file (`testLoadCreatesMissingFileAndFolder`) | A missing file and folder are created with a header row | File exists with the header | Passed |
| Add, search, filter, update (`testAddSearchFilterAndUpdate`) | IDs 1 and 2 are assigned; keyword, category, type and status filters; status update | Correct IDs and matches | Passed |
| Invalid input not stored (`testInvalidInputIsRejectedAndNotStored`) | A rejected report does not change the store | Count unchanged | Passed |
| Restart (`testRecordsSurviveRestart`) | Records are still there after a new store loads the file | Same records, next ID continues | Passed |
| Special characters (`testCsvSpecialCharactersAreStoredSafely`) | Commas and quotes in fields survive a save and load | Same text after reload | Passed |
| Capacity (`testCapacityLimit`) | The 101st record is refused | `StoreStatus::Full` | Passed |
| Wrong header (`testWrongHeaderStopsLoadingWithoutChangingFile`) | A file with a different header is refused and not changed | Load fails, file bytes unchanged | Passed |
| Malformed rows (`testMalformedRowsAreSkippedAndPreserved`) | Bad rows are skipped, kept in the file, and the next ID continues after the highest good ID (6 in this test) | Skipped count correct, rows kept | Passed |
| Future date on disk (`testFutureDatedRecordOnDiskStillLoads`) | A saved record with a later date still loads (only new reports are checked against today) | Loaded | Passed |
| Empty file (`testEmptyFileIsInitialized`) | An empty file gets a header and loads | Header written | Passed |
| Save failure (`testSaveFailureIsReportedAndRolledBack`) | The data folder is deleted, so the next save fails. The error is reported and the record is removed from memory | `SaveFailed`, count back to 1 | Passed |
| Not loaded (`testNotLoadedStoreDoesNotCreateFile`) | A store that did not load refuses changes and creates no file | `NotLoaded`, no file | Passed |
| Time zone (`testTimeZoneFromEnvironment`) | Setting `TZ=Asia/Tashkent` changes the server's date to the Asia/Tashkent date | Matches the Asia/Tashkent date | Passed |
| Static file rules (`testStaticFileRules`) | `index.html` resolves for `/`; `//` is treated like `/`; `..`, backslashes, and symbolic links are refused | Each rule gives the expected result | Passed |

**Limitations**: the time zone test calls `setenv` and `tzset`, which are POSIX functions. The unit tests passed
on both Linux and macOS (263 of 263 on each).

## Automated API tests

- **Tool**: `tests/api_test.sh`. It starts the real `campus_lost_found_server` binary on port 18080, sends
  requests with `curl`, restarts the server to check persistence, and deletes its temporary folder when it
  finishes.
- **Command**: `bash tests/api_test.sh` (run from the project root, after building)
- **Result**: `API tests passed: 146`, `API tests failed: 0`. Exit code 0.
- **Result on macOS**: 146 of 146 checks passed.

The script runs in sessions. Each session starts or restarts the server.

| Session | What it checks | Result |
|---|---|---|
| 1. Fresh data file | Health and meta responses; creating lost and found reports (201); validation errors (400) with exact messages; malformed JSON (400); listing and filters; item by ID; 404 and 400 for bad IDs; status change (200); bad status (400); unknown ID (404) | Passed |
| 2. Restart | Records and status changes are still there after restarting the server | Passed |
| 3. Simulated save failure | The data folder is deleted while the server runs. The create returns 500 with "could not be saved to disk". The record is not kept in memory (count stays at 4) | Passed |
| 3 (continued). Demo time zone, traversal | The meta response reports the Asia/Tashkent zone; path-traversal attempts (encoded and unencoded `..` forms, backslashes, and a NUL byte, listed in `TRAVERSAL_PATHS`) are refused | Passed |
| 4. Methods and symbolic links | Unsupported methods return 405 with the right `Allow` header; symbolic links inside `frontend/` are refused at request time | Passed |
| Parallel writes | Several creates sent at the same time all succeed and every ID is unique | Passed |
| 100-record limit | Filling to 100 records; the 101st create returns 507 "Storage is full."; the count stays at 100, and 100 records survive a restart | Passed |
| Cyrillic keyword search (added in the search fix) | Three reports are created (two Cyrillic, one English). Then 23 real searches run against a fresh server with its own data file: upper and lower case, a partial word, ё, е in place of ё, the Uzbek letters Қ, Ҳ, Ў and Ғ, description matches, unknown words, type and category filters, a status filter, and an empty keyword (all 3 records). Keywords are percent-encoded with `curl --data-urlencode` | Passed (26 checks) |
| Length limits in characters (added in the length fix) | A separate server and data file. 80 Cyrillic letters is accepted as a name and 81 refused; 40 emoji accepted and 41 refused; mixed text at 80 accepted and 81 refused; 500 Uzbek letters accepted for the description and 501 refused; 120 Cyrillic letters accepted for location and contact and 121 refused. Six boundary records are stored and the 80-letter name is read back unchanged. Four requests with raw malformed UTF-8 in the body (0xFF, overlong C0 80, a cut-off Cyrillic lead byte, and a lone `\ud800` escape) are refused with "valid JSON" and nothing is stored | Passed (19 checks) |
| Startup checks | The server refuses a missing frontend, a wrong CSV header, and a bad port. It refuses to start if `frontend/` contains a symbolic link | Passed |

**Limitations**: the API tests use `curl` and the `seq` command. The same script passed on both Linux and macOS.
The script's parallel-write check is a small load test (a few simultaneous requests). It is not a load or stress test.

## Automated browser tests

- **Tool**: `tests/browser_test.py`. It starts the real server on port 18090 with `TZ=Asia/Tashkent`, opens each
  page in a Chromium-based browser with Playwright, and checks what the user sees. It saves screenshots to `tests/screenshots/`.
- **Command**: `python3 tests/browser_test.py`
- **Browser used on Linux**: Google Chrome for Testing 153.0.8010.12, started through `/usr/bin/google-chrome`
  (headless).
- **Browser used on macOS**: Playwright's Chromium 148.0.7778.96 (Playwright 1.60.0), selected with `CHROME_PATH`.
  This is not Google Chrome for Testing. The exact command is in the macOS record.
- **Result**: `Browser checks passed: 55`, `Browser checks failed: 0`. Exit code 0 on Linux. On macOS, 55 of 55
  checks passed.
- **Note on one check**: the "server 400 detail" check rewrites the form's request in transit so the server
  refuses it. The script labels this as a simulated server error. It is the only check where the request is changed.

| Area | Checks | Result |
|---|---|---|
| Home and navigation | Home shows the empty state with no records; the header links reach all four pages | Passed |
| Category list | The dropdown matches `/api/meta`; there are exactly nine categories, including Other | Passed |
| Lost report form | Empty form shows a summary; a required field is marked invalid; an error text is shown for the name; a valid lost report shows the success panel and is stored as Lost and Active | Passed |
| Date limit | The date picker does not allow future dates; the server's date is the Asia/Tashkent date; the server reports the Asia/Tashkent offset | Passed |
| Backend messages in the form | A future date shows the backend's wording; a server 400 detail appears in the summary and on the field (simulated, see note above) | Passed |
| Found report form | "Report another" resets the form for a new report | Passed |
| Browse and search | All three reports are listed; keyword search narrows the list; the Found type filter returns 2 reports; the category filter narrows to 1; no matches shows the empty state; clearing filters restores all reports | Passed |
| Item details | Details open from a browse result; a status change persists after reloading the page; an unknown ID shows a not-found panel; a non-numeric ID shows an invalid-link panel | Passed |
| Sample data for screenshots | A 15-record dataset is loaded through the API for the screenshots (not hardcoded in the app) | Passed |
| Responsive layout | No horizontal scrolling on home, browse, both report forms and the details page at 375 px and at 1280 px (10 checks) | Passed |
| Storage full | The 100-record storage-full error is shown to the user | Passed |
| Network failure | With the server stopped, a page shows a readable message instead of a blank page | Passed |
| Console errors | No JavaScript errors were logged in the browser console during the run | Passed |

**Limitations**: Chromium-based browsers only (Google Chrome for Testing on Linux, Playwright's Chromium on macOS).
No Firefox, Safari or Edge test. The 375 px check is a width test in Chromium's device emulation of the layout,
not a test on a real phone. The "no horizontal overflow" check finds
horizontal scrolling but does not judge how the layout looks. That was checked separately in the visual review.

## Manual tests

These tests were done by a person looking at the application, not by a script.

| What | How | Result | Limitation |
|---|---|---|---|
| Visual review of the desktop and phone-width pages | The screenshots saved by the browser tests were opened and checked against the PRD colour palette and layout: home (desktop and 375 px), browse at 375 px, the lost-item form at desktop width, the found-item form at 375 px, and the details page at 375 px | Reviewed. Fixes were made during Phase 4 for visual defects (undefined CSS variables, off-palette colours, layout problems). | Done by looking at PNG files in this workspace. Some screenshots were checked only at thumbnail size. This is not a review on a real device. |
| Manual checks on the MacBook | Startup, visual inspection, Cyrillic search, status updates and persistence after restart on macOS 26.3; responsive layout in Chrome | Passed (see the macOS record) | Chrome only. Safari and real devices were not tested |

## Integration checks

These checks cover the boundary between the website and the C++ backend.

| PRD 12.3 requirement | How it was checked | Result |
|---|---|---|
| 1. The frontend can talk to the backend | Browser tests load data from `/api/meta` and `/api/items`; API tests call the same routes with curl | Passed |
| 2. Submitting a form creates a real backend record | Browser test: a valid lost report is submitted, then `GET /api/items?type=Lost` returns exactly one record with status Active | Passed |
| 3. New records appear in browse and search | Browser tests: browse lists all three reports; keyword search finds a new record | Passed |
| 4. Search and filters return correct results | Browser tests (keyword, type, category, no-match, clear filters) and API tests (filters and bad filter values) | Passed |
| 5. Status changes reach the backend | Browser test: change status on the details page, reload, and the new status is shown. API session 1 checks the PUT response. | Passed |
| 6. Changes are saved to persistent storage | API session 2 and unit test `testRecordsSurviveRestart` | Passed |
| 7. Records remain after restarting the application | API session 2 restarts the real server binary and checks the records and statuses | Passed |
| Cyrillic search from the page (added in the search fix) | Browser test: a Cyrillic report is created through the API, then the browse page's keyword box gets `кошелёк` and `КОШЕЛЁК`. Each time the report is listed, and clearing the filters shows all four reports | Passed (3 checks) |
| Length limits agree between the form and the backend (added in the length fix) | `maxlength` on the name, description, location and contact fields of both report forms equals 80, 500, 120 and 120. Typing 100 Cyrillic letters into the name field leaves 80. Typing 50 emoji leaves 40 (80 UTF-16 units). The Lost form is then submitted with the 40-emoji name, the success panel shows, and the backend stores that exact name. The backend accepts an 80-letter Cyrillic name and refuses an 81-letter one with the 80-character message | Passed (13 checks) |

## Cyrillic search fix: regression evidence

The Cyrillic checks were written before the fix was applied, and they were then run against the old search
code to confirm that they detect the bug.

- **Old search code** (the original ASCII-only `containsIgnoreCase`, restored in a separate copy of the
  project, with `foldCase` replaced by an identity function): `backend_tests` failed 24 checks, and
  `api_test.sh` failed 9 of its 26 new checks. Twenty-two of the 24 unit failures and all 9 API failures
  are Cyrillic cases. The other two unit failures are: the English check `foldCase("Black WALLET 42!")`,
  which fails only because the identity stub does not lower-case anything; and the stray-byte check
  `containsIgnoreCase("abc\xB0", "\xB0")`, which the old code matched and the new code correctly refuses. All English search checks
  (`containsIgnoreCase` and the English API keyword checks) passed with the old code.
- **New search code** (`foldCase` in `backend/Item.cpp`): all 263 unit checks and all 146 API checks pass.
- **Browser test**: the two new Cyrillic checks pass on the new code. The browser test was not run against the old code.

Commands used for the regression run (on Linux, from a temporary copy of the project):
`cmake --build build` then `./build/backend_tests`, and `bash tests/api_test.sh /path/to/old/build/campus_lost_found_server`.

## Length counting fix: regression evidence

The length checks were written before the fix. They were then run against the old code to confirm that they
detect the bug. The old code is the same project with `utf8TextLength` replaced by a function that returns the
byte count and does no UTF-8 check. That is the old `value.size()` behaviour.

- **Unit tests**: 47 of 263 checks failed. The failing lines (21 distinct lines, several repeated in loops) all
  belong to four new groups: `testUtf8TextLength`, `testCyrillicAndEmojiLengthLimits`,
  `testMalformedUtf8IsRejectedInEveryTextField` and `testMalformedUtf8RowIsSkippedAndPreserved`. Every other
  group passed.
- **API tests**: 9 of the 19 new length checks failed. These are the valid cases that the old byte count
  refused: 80 Cyrillic letters as a name, 40 emoji as a name, mixed text of 80 characters, 500 Uzbek letters
  as a description, 120 Cyrillic letters as a location and as contact information, the six stored boundary
  records, the 80-letter name read back unchanged, and the malformed-names-not-stored count. The 6 over-limit
  refusals and the 4 malformed-body refusals passed on the old code too. The old code refused the over-limit
  cases already, and the JSON parser refuses malformed bodies before validation runs.
- **Browser tests**: not run against the old code. The `maxlength` attribute values did not change, so those
  checks are not evidence for this fix. The typing and backend-boundary checks in the browser test are evidence
  for it, but they were not run against the old code.
- **New code**: all 263 unit checks, all 146 API checks and all 55 browser checks pass.

Commands used for the old-code run (on Linux, from a temporary copy of the project, with the function body
replaced as above): `cmake --build build --target backend_tests` then `./build/backend_tests`, and
`bash tests/api_test.sh /path/to/old/build/campus_lost_found_server`.

## Known gaps in testing

- **macOS**: the build, unit, API, browser and manual checks were run. The macOS record lists what was not run
  (Safari, Firefox, Edge, real devices, paths with spaces).
- **Other browsers**: only Chromium-based browsers were tested (Google Chrome for Testing on Linux, Playwright's
  Chromium on macOS). Safari, Firefox and Edge were not.
- **Real devices**: no tests on a real phone or tablet.
- **Accessibility**: the frontend includes some accessibility work (for example, the success panel takes focus
  when a report is saved). No screen reader test and no automated accessibility audit were run.
- **Load**: no load or stress test beyond the small parallel-write check.
- **Concurrency across processes**: the mutex protects one server process. Two server processes sharing one CSV
  file were not tested.
- **Letters outside the supported set**: Kazakh, Kyrgyz and Tajik-only letters (for example Ә, Ң, Ө, Ү) are
  not case-folded. One unit check documents this (`Ә` is unchanged). Latin-script Uzbek was not tested separately;
  only Latin A to Z is folded.
- **Length counting**: limits count UTF-16 code units, as the browser's `maxlength` does. Characters above U+FFFF
  (most emoji) therefore count 2 each. The error text still says "characters", so it is not exact for those
  characters. This was checked on Linux and macOS, with the browser checks run in Chromium-based browsers.
- **Authentication**: there is none, so no tests of permissions or ownership exist. Nothing in the project
  claims that status changes are protected.

## macOS verification record (student's MacBook)

Run on the student's MacBook. The date of these runs was not recorded.

| Item | Value |
|---|---|
| Hardware and OS | macOS 26.3, ARM64 (Apple Silicon), model Mac17,3 |
| C++ compiler | Apple Clang 21.0.0.21000101 |
| CMake | 4.5.1 |
| Python | 3.9.6 |
| Playwright | 1.60.0 |
| Browser for browser tests | Playwright Chromium 148.0.7778.96 |

### Build and automated tests

| # | Check | Command | Result |
|---|---|---|---|
| 1 | CMake configuration | `cmake -S . -B build` | Succeeded |
| 2 | C++ build | `cmake --build build` | Succeeded. Warning output not recorded, so no zero-warning claim is made |
| 3 | Unit tests | `./build/backend_tests` | 263 of 263 passed |
| 4 | API tests | `bash tests/api_test.sh` | 146 of 146 passed |
| 5 | Browser tests | Command below | 55 of 55 passed |
| | **Total** | | **464 of 464 passed** |

Browser test command used on macOS:

```
CHROME_PATH="$(python -c 'from playwright.sync_api import sync_playwright; p = sync_playwright().start(); print(p.chromium.executable_path); p.stop()')" python tests/browser_test.py
```

This sets `CHROME_PATH` to the Chromium binary that Playwright reports. The browser is Playwright's Chromium,
not Google Chrome for Testing, which the Linux run used.

### Manual checks

| Check | Result |
|---|---|
| Startup | Passed |
| Visual inspection | Passed |
| Cyrillic case-insensitive search | Passed |
| Status updates | Passed |
| Persistence after restart | Passed |
| Responsive layout in Chrome | Passed |

### Not run on macOS

- Safari, Firefox and Edge.
- Real phones and tablets.
- Running the project from a folder whose name contains a space.
- Compiler warning output: not recorded (see build check 2).

The length limits in the forms are covered by the automated browser run (55 of 55). No separate manual check
of those limits was recorded.
