# Campus Lost & Found

Campus Lost & Found is a web-based system that allows students to report lost and found items, browse and search reports, and update report statuses. It is designed to make it easier for students to reconnect with their belongings.

**Live website:** https://campus-lost-and-found-d63c.onrender.com  
**GitHub repository:** https://github.com/StrawHat-code/campus-lost-and-found

The application uses a C++17 backend and a frontend built with HTML, CSS, and JavaScript. The backend handles HTTP requests, validates submitted information, manages item reports, and provides an API for the website.

The project supports two storage modes:

- **Local development:** records can be stored in a CSV file.
- **Deployed application:** records are stored persistently in a Supabase PostgreSQL database.

The deployed application runs in a Docker container hosted on Render. The C++ backend also serves the frontend files, so the website and API are available through the same address.

## Main features

- Report a lost item.
- Report a found item.
- Browse submitted reports.
- Search by keyword in the item name or description (not in the location).
- Filter reports by category, type (Lost or Found), and status (Active, Returned, or Closed).
- Open a report to view its full details and contact information.
- Change a report's status to Active, Returned, or Closed.
- Validate submitted information and display helpful error messages.
- Store reports persistently using CSV locally or PostgreSQL in the deployed application.

Keyword search is case-insensitive for English letters A–Z, Russian Cyrillic letters А–Я and Ё, and Uzbek Cyrillic letters Ў, Ғ, Қ and Ҳ. See Known limitations for the exact supported character set.

## Technology stack

| Part | Technology |
|---|---|
| Backend language | C++17 |
| Build system | CMake |
| HTTP server | cpp-httplib v0.67.0 |
| JSON | nlohmann/json v3.12.0 |
| Frontend | HTML5, CSS3, vanilla JavaScript (ES modules) |
| Local storage | CSV file |
| Deployed storage | PostgreSQL through Supabase |
| Database client | PostgreSQL libpq |
| Containerization | Docker |
| Hosting | Render |
| Font | DM Sans 5.3.0 |

The exact versions and checksums of the vendored libraries are recorded in `third_party/VERSIONS.md`.

## Architecture

The application follows a simple client-server architecture:

1. The browser displays the frontend, built with HTML, CSS, and JavaScript.
2. The frontend sends HTTP requests to the C++ backend.
3. The backend validates requests and handles the application's business logic.
4. The storage layer saves and retrieves reports.
5. In the deployed environment, the storage layer connects to Supabase PostgreSQL. In local CSV mode, it reads and writes the configured CSV file.

The same C++ server serves both the frontend files and the API.

### Deployment architecture

The deployed application uses the following services:

- **Render:** hosts the Docker container running the C++ backend.
- **Docker:** packages the application and its runtime dependencies.
- **Supabase:** provides the PostgreSQL database used to store reports persistently.
- **GitHub:** stores the project source code and is connected to the Render deployment.

The deployed backend reads its database connection string from the `DATABASE_URL` environment variable. The connection string is configured privately in Render and is not included in the source code.

## Project layout

```text
backend/          C++ source files (server, API, storage, validation)
frontend/         Website files (pages, CSS, JavaScript, fonts)
third_party/      Vendored cpp-httplib and nlohmann/json
tests/            Unit, API and browser tests
data/             Local CSV data files
CMakeLists.txt    CMake build configuration
Dockerfile        Docker image build instructions
.dockerignore     Files excluded from the Docker build context
```

## Prerequisites

To build and run the project locally, you need:

- CMake 3.16 or newer.
- A C++17 compiler, such as clang++ or g++.
- PostgreSQL development libraries (`libpq`) and headers.
- Git (to clone the repository).

For browser tests, you also need Python 3, the `playwright` Python package, and a Chromium-based browser.

The two C++ libraries, cpp-httplib and nlohmann/json, are already included in `third_party/`. PostgreSQL is an external dependency.

## Build on Linux

Install the required tools and PostgreSQL development package. On Debian or Ubuntu:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libpq-dev
```

From the project root, build the application:

```bash
cmake -S . -B build
cmake --build build
```

This creates:

- `build/campus_lost_found_server` — the web server.
- `build/backend_tests` — the backend unit tests.

## Build on macOS

These instructions were tested on macOS 26.3 with Apple Silicon.

1. Install the Apple command-line tools:

```bash
xcode-select --install
```

2. Install CMake and PostgreSQL client libraries with Homebrew:

```bash
brew install cmake libpq
```

3. Check the installed tools:

```bash
clang++ --version
cmake --version
```

4. Go to the project directory and configure the build. If Homebrew installed `libpq` in its standard Apple Silicon location:

```bash
cmake -S . -B build \
  -DPostgreSQL_INCLUDE_DIR=/opt/homebrew/opt/libpq/include \
  -DPostgreSQL_LIBRARY=/opt/homebrew/opt/libpq/lib/libpq.dylib
```

5. Build the application:

```bash
cmake --build build
```

The build configuration may need different `libpq` paths on Intel Macs or systems with a custom Homebrew installation.

## Start the backend locally

Run these commands from the project root:

```bash
TZ=Asia/Tashkent ./build/campus_lost_found_server 8080 data/items.csv frontend
```

The command-line arguments are:

- Port: `8080` by default.
- Data file: `data/items.csv` by default.
- Frontend directory: `frontend` by default.

The `TZ=Asia/Tashkent` setting makes date validation use the Tashkent time zone.

### CSV storage mode

When `DATABASE_URL` is not configured, the application uses CSV storage.

On first startup, if data/items.csv does not exist, the application creates it automatically with the required CSV header. The server should therefore start with no reports.

To use the demonstration data:

```bash
TZ=Asia/Tashkent ./build/campus_lost_found_server 8080 data/demo_items.csv frontend
```

`data/demo_items.csv` contains five fictional reports with placeholder contacts (`@example.edu`).

Changes made while running the application are saved to the selected CSV file. To avoid modifying the original demonstration data, make a copy first:

```bash
cp data/demo_items.csv data/demo_run.csv
TZ=Asia/Tashkent ./build/campus_lost_found_server 8080 data/demo_run.csv frontend
```

### PostgreSQL storage mode

When a non-empty `DATABASE_URL` environment variable is configured, the backend uses PostgreSQL storage instead of CSV storage.

For local database testing, configure `DATABASE_URL` in your shell with a valid PostgreSQL connection string. Do not commit database credentials or connection strings to GitHub.

The deployed application uses this mode with its Supabase database.

### Server startup

When the server starts, it prints information about the selected time zone and the date used for future-date validation.

For CSV mode, the output includes the number of records loaded from the selected file.

For database mode, the application connects to PostgreSQL and loads the stored reports.

The server listens on the configured port. Press `Ctrl+C` to stop it.

If port 8080 is already in use, choose another port, for example:

```bash
TZ=Asia/Tashkent ./build/campus_lost_found_server 8090 data/items.csv frontend
```

Then open `http://127.0.0.1:8090`.

## Open and use the website

### Local application

While the local server is running, open:

http://127.0.0.1:8080

- **Home:** displays the newest reports and the total report count.
- **Report lost / Report found:** submit a new item report. Validation errors are displayed next to the relevant fields.
- **Browse:** view reports, search by keyword, and apply filters.
- **Report details:** view a report's complete information and contact details, and change its status.

### Deployed application

The publicly accessible website is available at:

https://campus-lost-and-found-d63c.onrender.com

The deployed application uses the same frontend and C++ backend, with Supabase PostgreSQL for persistent report storage.

The Render free service may become inactive after a period without requests. When this happens, the first visit can take longer while the service starts again. This is expected behavior for the free hosting tier.

## Screenshots

The project includes browser-test screenshots at a 1280-pixel width in `tests/screenshots/`.

- Report form: `tests/screenshots/report-lost_1280.png`
- Browse page with filters: `tests/screenshots/browse_1280.png`
- Item details with status controls: `tests/screenshots/item_1280.png`

![Report a lost item form](tests/screenshots/report-lost_1280.png)

![Browse page with filters](tests/screenshots/browse_1280.png)

![Item details with status controls](tests/screenshots/item_1280.png)

## Sample inputs

The sample data uses fictional items and placeholder contact information.

A new report can be submitted through the website or through the API while the server is running:

```bash
curl -X POST http://127.0.0.1:8080/api/items \
  -H "Content-Type: application/json" \
  -d '{"name":"Blue water bottle","category":"Water Bottle","description":"Blue steel bottle with a sticker of a fox",
       "location":"Library, second floor","date":"2026-11-20","type":"Lost",
       "contact":"student@example.edu"}'
```

An invalid input returns HTTP 400 with an error message explaining what needs to be fixed. For example, a future date returns:

```text
Date cannot be in the future.
```

## Where the data is stored

The application supports two storage methods.

### Local CSV storage

When `DATABASE_URL` is not configured, reports are stored in the selected CSV file. By default, this is:

`data/items.csv`

The first line contains the column names:

```text
id,name,category,description,location,date,type,status,contact
```

Each subsequent line represents one report.

Text containing commas, double quotes, or line breaks is handled using CSV quoting rules. Changes are written to a temporary file before replacing the original file to reduce the risk of leaving a partially written file after an interrupted save.

### Deployed PostgreSQL storage

The live application uses a PostgreSQL database hosted by Supabase.

Reports are stored in the `public.items` table. The database contains fields for the report ID, item name, category, description, location, date, report type, status, contact information, and creation timestamp.

The backend connects to the database using the PostgreSQL `libpq` client library and the `DATABASE_URL` environment variable.

The database connection string is stored as a private environment variable in Render. It is not included in the repository.

## Run the tests

Run these commands from the project root after building:

```bash
./build/backend_tests
bash tests/api_test.sh
python3 tests/browser_test.py
```

- `./build/backend_tests` runs the backend unit tests.
- `bash tests/api_test.sh` starts its own server on port 18080, sends HTTP requests using `curl`, and removes its temporary files when finished.
- `python3 tests/browser_test.py` starts its own server on port 18090 and tests the website in a Chromium-based browser using Playwright. It saves screenshots to `tests/screenshots/`.

To test a different server build, pass its path:

```bash
bash tests/api_test.sh build/campus_lost_found_server
```

### Browser tests

The browser tests use `/usr/bin/google-chrome` by default on Linux. To use another browser, set `CHROME_PATH`:

```bash
CHROME_PATH="/path/to/chrome" python3 tests/browser_test.py
```

On macOS, install Playwright's Chromium browser:

```bash
python3 -m playwright install chromium
```

The verified macOS run used Playwright's Chromium executable:

```bash
CHROME_PATH="$(python -c 'from playwright.sync_api import sync_playwright; p = sync_playwright().start(); print(p.chromium.executable_path); p.stop()')" python tests/browser_test.py
```

See `docs/TESTING.md` for the full testing records and details of what each test checks.

## Known limitations

- **No login:** anyone who can access the website can submit reports, view contact details, and change report statuses. The project does not have user accounts or ownership checks.
- **Maximum 100 records:** the storage implementation uses a fixed-size array. When it is full, new reports are refused with HTTP 507.
- **Keyword search skips the location field:** it searches the item name and description only.
- **Limited case-insensitive search:** upper- and lowercase letters are treated as equivalent for English A–Z, Russian Cyrillic А–Я and Ё, and Uzbek Cyrillic Ў, Ғ, Қ and Ҳ. Other letters are not included. For example, Kazakh Ә and Kyrgyz Ң, Ө and Ү are not case-folded, and the Latin apostrophe ʻ is compared exactly.
- **Length limits count UTF-16 code units:** name, description, location, and contact are limited to 80, 500, 120, and 120 units respectively. Characters above U+FFFF, such as most emoji, count as two units. Text that is not valid UTF-8 is refused.
- **No delete or edit:** reports can be created and their statuses changed, but existing report details cannot be edited or deleted through the website.
- **No pagination:** matching reports are returned in one list.
- **Single server process:** the application is designed to run as one server process. Running multiple instances against the same local CSV file is not supported.
- **Free hosting limitations:** the Render free service can sleep after inactivity, causing a delay on the first request after it wakes up.
- **Browser testing coverage:** browser tests cover Chromium-based browsers. Safari, Firefox, Edge, and real phones or tablets have not been tested. The 375-pixel check is a layout-width test using Chromium device emulation, not a test on a physical phone.

## Environments that were actually tested

| Environment | What was run | Result |
|---|---|---|
| Linux workspace (Ubuntu 24.04 userland) | Build with g++ 13.3.0 and CMake 3.28.3 | Built with 0 warnings |
| Linux workspace | Build with clang++ 18.1.3 and `-Werror` | Built with 0 errors |
| Linux workspace | `./build/backend_tests` | 263 of 263 checks passed |
| Linux workspace | `bash tests/api_test.sh` | 146 of 146 checks passed |
| Linux workspace | `python3 tests/browser_test.py` (Playwright 1.63.0, Chrome for Testing 153) | 55 of 55 checks passed |
| macOS 26.3, Apple Silicon | CMake configuration and C++ build | Succeeded |
| macOS 26.3 | `./build/backend_tests` | 263 of 263 checks passed |
| macOS 26.3 | `bash tests/api_test.sh` | 146 of 146 checks passed |
| macOS 26.3 | `python tests/browser_test.py` with Playwright's Chromium 148 | 55 of 55 checks passed |
| macOS 26.3 | Manual checks: startup, visual inspection, Cyrillic search, status updates, persistence after restart, responsive layout in Chrome | Passed |
| Docker on macOS | Linux Docker image build and local container test | Build and application startup succeeded |
| Docker on macOS | API request and report submission using the container | Passed |
| Render + Supabase | Deployed website, report submission, and database persistence | Verified |

The Linux and macOS automated test runs each passed 464 of 464 checks. Docker was also built and tested locally, and the deployed application was verified using Render and Supabase.

See `docs/TESTING.md` for the detailed test records.
