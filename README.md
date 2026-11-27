# Campus Lost & Found

Campus Lost & Found is a small website where students can report a lost item, report an item they
found, search the reports, and mark a report as Returned or Closed.

The backend is a C++17 program. It receives HTTP requests, checks the data, keeps the records in an
array, and saves them to a CSV file. The website is plain HTML, CSS and JavaScript. The same C++
program also serves the website files, so the browser and the backend run on the same address
(`http://127.0.0.1:8080`) and no extra setup is needed.

## Main features

- Report a lost item (the report is stored with type Lost).
- Report a found item (the report is stored with type Found).
- Browse all reports, newest last.
- Search by keyword in the item name or description (not in the location). Upper and lower case are
  treated as the same for English letters A to Z, Russian Cyrillic letters А to Я and Ё, and Uzbek
  Cyrillic letters Ў, Ғ, Қ and Ҳ (see Known limitations for the exact list).
- Filter by category, by type (Lost or Found), and by status (Active, Returned or Closed).
- Open a report to see its full details and contact information.
- Change a report's status to Active, Returned or Closed.
- Keep all records in a CSV file, so they are still there after the server is restarted.

## Technology stack

| Part | What is used |
|---|---|
| Backend language | C++17 |
| Build system | CMake (3.16 or newer) |
| HTTP server | cpp-httplib v0.67.0 (single header, MIT), in `third_party/` |
| JSON | nlohmann/json v3.12.0 (MIT), in `third_party/` |
| Storage | One CSV file, `data/items.csv` |
| Frontend | HTML5, CSS3, vanilla JavaScript (ES modules) |
| Font | DM Sans 5.3.0 (SIL Open Font License 1.1), in `frontend/assets/fonts/` |

The exact versions and checksums are recorded in `third_party/VERSIONS.md`.

## Project layout

```
backend/          C++ source files (server, API routes, storage, validation)
frontend/         Website files (pages, CSS, JavaScript, font)
third_party/      Vendored cpp-httplib and nlohmann/json
tests/            Unit, API and browser tests
data/items.csv    The record file (header row only in this copy)
CMakeLists.txt    Build configuration
```

## Prerequisites

- CMake 3.16 or newer
- A C++17 compiler: clang++ or g++
- Only for the browser tests: Python 3, the `playwright` Python package, and a Chromium-based browser.
  On Linux the tests use Google Chrome (`/usr/bin/google-chrome` by default). On macOS the tests use the
  Chromium build that Playwright installs, selected with `CHROME_PATH` (see Run the tests).

No internet connection is needed to build the project. Both C++ libraries are already in
`third_party/`.

## Build on Linux (tested)

From the project root:

```
cmake -S . -B build
cmake --build build
```

This creates `build/campus_lost_found_server` (the web server) and `build/backend_tests` (the unit
tests).

## Build on macOS (tested on macOS 26.3, Apple Silicon)

These steps were run on a MacBook with macOS 26.3 (ARM64). CMake configuration and the C++ build
succeeded, using Apple Clang 21.0.0.21000101 and CMake 4.5.1. The compiler's warning output was not
recorded, so this README makes no claim about warnings.

1. Open Terminal and install the Apple command-line tools, which include `clang++`:

   ```
   xcode-select --install
   ```

   If the tools are already installed, the command says so and does nothing.

2. Install CMake 3.16 or newer. With Homebrew:

   ```
   brew install cmake
   ```

   Or download the macOS installer from <https://cmake.org/download/>.

3. Check the tools:

   ```
   clang++ --version
   cmake --version
   ```

4. Go to the project folder (the folder that contains `CMakeLists.txt`) and build:

   ```
   cd path/to/campus-lost-and-found
   cmake -S . -B build
   cmake --build build
   ```

## Start the backend

Run these commands from the project root. The arguments are optional and are listed after the
command.

```
TZ=Asia/Tashkent ./build/campus_lost_found_server 8080 data/items.csv frontend
```

- Port: `8080` by default.
- Data file: `data/items.csv` by default (the empty default file, header only).
- Frontend folder: `frontend` by default.

### Start with the empty default data file

Use the command above as written. `data/items.csv` contains only the header row, so the site starts with no
reports and the server prints `Loaded 0 record(s)`.

### Start with the demonstration data file

`data/demo_items.csv` contains five fictional reports with placeholder contacts (`@example.edu`). To use it,
replace the data-file argument:

```
TZ=Asia/Tashkent ./build/campus_lost_found_server 8080 data/demo_items.csv frontend
```

The server prints `Loaded 5 record(s)`. Changes you make (new reports or status updates) are saved to the file you
start with. To keep `demo_items.csv` unchanged, copy it first and start the server with the copy:

```
cp data/demo_items.csv data/demo_run.csv
TZ=Asia/Tashkent ./build/campus_lost_found_server 8080 data/demo_run.csv frontend
```

The `TZ=Asia/Tashkent` part sets the time zone. The server uses it to decide what "today" is, so
the rule "no future dates" follows that time zone and not the computer's own setting. When the
server starts, it prints the time zone it is using:

```
Loaded 0 record(s) from data/items.csv
TZ setting: Asia/Tashkent
Server date for future-date checks: 2026-11-23 (time zone: +05 +0500)
Campus Lost & Found running at http://127.0.0.1:8080  (website and API; press Ctrl+C to stop)
```

The date in your output will match the day you run the server. Press Ctrl+C to stop the server.

The same command was run in Terminal on macOS 26.3, and the server started and the website worked there. If the
server prints `Could not listen on port 8080`, another program is using that port. Start the
server with a different port, for example `./build/campus_lost_found_server 8090`, and open
the matching address.

## Open and use the website

While the server is running, open <http://127.0.0.1:8080> in a browser.

- **Home**: shows the three newest reports and the total count.
- **Report lost / Report found**: fill in the form and submit it. The server checks the form, and
  any problem is shown next to the field. A successful report shows a confirmation and its new ID.
- **Browse**: lists all reports. Use the keyword box and the filters. The filters are also kept in
  the web address, so a search can be shared or bookmarked.
- **Report details**: select a report in the list to see the full details, its contact
  information, and the buttons that change its status.

The server listens only on `127.0.0.1`, so the site can be opened only from the same computer.

## Screenshots

These screenshots come from the browser tests at a 1280-pixel width. They are in `tests/screenshots/`.

- Report form: `tests/screenshots/report-lost_1280.png`
- Browse page with filters: `tests/screenshots/browse_1280.png`
- Item details with status controls: `tests/screenshots/item_1280.png`

![Report a lost item form](tests/screenshots/report-lost_1280.png)

![Browse page with filters](tests/screenshots/browse_1280.png)

![Item details with status controls](tests/screenshots/item_1280.png)

## Sample inputs

The sample data uses invented items and the placeholder address `student@example.edu`. Enter one through the form,
or send it with `curl` while the server is running:

```
curl -X POST http://127.0.0.1:8080/api/items \
  -H "Content-Type: application/json" \
  -d '{"name":"Blue water bottle","category":"Water Bottle","description":"Blue steel bottle with a sticker of a fox",
       "location":"Library, second floor","date":"2026-11-20","type":"Lost",
       "contact":"student@example.edu"}'
```

An invalid input returns HTTP 400 with a message that explains what to fix. For example, a date in the future gives
`Date cannot be in the future.`

## Where the data is stored

All records are in one CSV file: `data/items.csv` (relative to the project root, unless another path is
given on the command line). The first line is a header row. Each later line is one record:

```
id,name,category,description,location,date,type,status,contact
```

Text that contains a comma, a double quote or a line break is wrapped in double quotes. Each change is
written to a temporary copy first, and that copy then replaces the real file, so an interrupted save
does not leave a half-written file behind. If the file has a line the server cannot read, that line is
kept exactly as it is and is counted in `GET /api/health`.

## Run the tests

Run these from the project root, after building. These are the Linux commands. On macOS the unit and
API commands are the same, and the browser command is given below.

```
./build/backend_tests
bash tests/api_test.sh
python3 tests/browser_test.py
```

- `./build/backend_tests` runs the unit tests (no network needed).
- `bash tests/api_test.sh` starts its own server on port 18080, sends real HTTP requests with `curl`,
  and removes its temporary files when it finishes. To test a different build, pass the server path,
  for example `bash tests/api_test.sh build/campus_lost_found_server`.
- `python3 tests/browser_test.py` starts its own server on port 18090 and drives the pages in a Chromium-based browser
  with Playwright. It saves screenshots to `tests/screenshots/`.

The browser tests use `/usr/bin/google-chrome` by default on Linux. To use another browser, set `CHROME_PATH`:

```
CHROME_PATH="/path/to/chrome" python3 tests/browser_test.py
```

**On macOS**, `/usr/bin/google-chrome` does not exist. The verified macOS run pointed `CHROME_PATH` at the
Chromium build that Playwright installs (install it with `python3 -m playwright install chromium`). The
command used was:

```
CHROME_PATH="$(python -c 'from playwright.sync_api import sync_playwright; p = sync_playwright().start(); print(p.chromium.executable_path); p.stop()')" python tests/browser_test.py
```

This is Playwright's Chromium 148.0.7778.96, not Google Chrome for Testing, which the Linux run used.
The browser tests passed 55 of 55 on macOS. See `TESTING.md` for the results and what each test checks.

## Known limitations

- **No login.** Anyone who can open the site can report items, see contact details, and change any
  status. The project has no user accounts, so ownership is not checked.
- **Maximum 100 records.** The storage is a fixed-size array. When it is full, new reports are refused
  with HTTP 507.
- **Keyword search skips the location field.** It searches the name and description only.
- **Case-insensitive search covers a named set of letters.** Upper and lower case are treated as the same
  for English A to Z, Russian Cyrillic А to Я and Ё, and Uzbek Cyrillic Ў, Ғ, Қ and Ҳ. No other letters
  are claimed. For example, Kazakh Ә and Kyrgyz Ң, Ө and Ү are not case-folded, and the Latin apostrophe ʻ
  is compared exactly. The unit and API tests passed on Linux and macOS, and the browser tests checked
  Cyrillic search from the page. Examples: `Кошелёк` finds `кошелёк` and `КОШЕЛЁК`; `Қалам` finds `қалам`.
- **Length limits count UTF-16 code units, as the browser's `maxlength` does.** Name, description, location
  and contact are limited to 80, 500, 120 and 120 units. Latin and Cyrillic letters count 1 each, so a name
  holds 80 Cyrillic letters. Characters above U+FFFF, such as most emoji, count 2 each (40 emoji fit a name).
  The error message still says "characters", which is not exact for those. Text that is not valid UTF-8 is
  refused.
- **No delete and no edit.** A report can only be created and have its status changed.
- **No paging or sorting options.** All matching reports are returned in one list, oldest first.
- **One server process.** The CSV file is written by this single program. Running two servers on the
  same data file is not supported, and this was not tested.
- **Local use only.** The server does not use HTTPS and listens on `127.0.0.1` only.
- **Browser testing covers Chromium-based browsers only.** Linux used Google Chrome for Testing 153; macOS
  used Playwright's Chromium 148. Safari, Firefox, Edge and real phones or tablets were not tested. The
  375-pixel check is a layout width test in Chromium's device emulation, not a test on a real phone.

## Environments that were actually tested

| Environment | What was run | Result |
|---|---|---|
| Linux workspace (Ubuntu 24.04 userland) | Build with g++ 13.3.0 and CMake 3.28.3 | Built with 0 warnings |
| Linux workspace | Build with clang++ 18.1.3 and `-Werror` | Built with 0 errors |
| Linux workspace | `./build/backend_tests` | 263 of 263 checks passed |
| Linux workspace | `bash tests/api_test.sh` | 146 of 146 checks passed |
| Linux workspace | `python3 tests/browser_test.py` (Playwright 1.63.0, Chrome for Testing 153) | 55 of 55 checks passed |
| macOS 26.3, Apple Silicon (ARM64) | CMake configuration and C++ build (Apple Clang 21.0.0.21000101, CMake 4.5.1) | Succeeded. Warning output not recorded |
| macOS 26.3 | `./build/backend_tests` | 263 of 263 checks passed |
| macOS 26.3 | `bash tests/api_test.sh` | 146 of 146 checks passed |
| macOS 26.3 | `python tests/browser_test.py` with `CHROME_PATH` set to Playwright's Chromium (Playwright 1.60.0, Chromium 148.0.7778.96) | 55 of 55 checks passed |
| macOS 26.3 | Manual checks: startup, visual inspection, Cyrillic search, status updates, persistence after restart, responsive layout in Chrome | Passed |

Both platforms reached 464 of 464 automated checks. Safari, Firefox, Edge and real phones or tablets have
not been tested on either platform. `TESTING.md` has the full records.
