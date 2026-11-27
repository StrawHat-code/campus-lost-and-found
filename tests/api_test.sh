#!/usr/bin/env bash
# api_test.sh
# Integration tests for the HTTP API. These tests start the real server
# binary, send real HTTP requests with curl, restart the server to check
# persistence, and simulate a failed save.
#
# Usage (from the project root, after building):
#   tests/api_test.sh [path-to-server-binary]
#
# Requirements: bash, curl. Uses port 18080 by default (override with PORT=...).
# Uses a temporary folder, which is removed when the script exits.

set -u

BIN="${1:-build/campus_lost_found_server}"
PORT="${PORT:-18080}"
BASE="http://127.0.0.1:${PORT}"
PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FRONTEND="${PROJECT_ROOT}/frontend"
WORK="$(mktemp -d)"
DATA_DIR="${WORK}/data"
DATA_FILE="${DATA_DIR}/items.csv"
SERVER_PID=""
PASS=0
FAIL=0
STATUS=""
BODY=""

cleanup() {
    stop_server
    rm -rf "${WORK}"
}
trap cleanup EXIT

start_server() {
    "${BIN}" "${PORT}" "${DATA_FILE}" "${FRONTEND}" > "${WORK}/server.log" 2>&1 &
    SERVER_PID=$!
    for _ in $(seq 1 100); do
        if curl -s -o /dev/null "${BASE}/api/health"; then
            return 0
        fi
        sleep 0.1
    done
    echo "FAIL: server did not start. Log:"
    cat "${WORK}/server.log"
    return 1
}

stop_server() {
    if [ -n "${SERVER_PID}" ]; then
        kill "${SERVER_PID}" 2>/dev/null
        wait "${SERVER_PID}" 2>/dev/null
        SERVER_PID=""
    fi
}

# request METHOD PATH [JSON_BODY]
# Sets STATUS (HTTP code) and BODY (response text).
request() {
    local method="$1"
    local path="$2"
    local data="${3:-}"
    local out
    if [ -n "${data}" ]; then
        out=$(curl -s -X "${method}" -H 'Content-Type: application/json' \
              --data-binary "${data}" -w '\n%{http_code}' "${BASE}${path}")
    else
        out=$(curl -s -X "${method}" -w '\n%{http_code}' "${BASE}${path}")
    fi
    STATUS="${out##*$'\n'}"
    BODY="${out%$'\n'*}"
}

# expect DESCRIPTION EXPECTED_STATUS [TEXT_THAT_MUST_APPEAR]
expect() {
    local description="$1"
    local want_status="$2"
    local want_text="${3:-}"
    if [ "${STATUS}" = "${want_status}" ] && { [ -z "${want_text}" ] || [[ "${BODY}" == *"${want_text}"* ]]; }; then
        PASS=$((PASS + 1))
        echo "PASS: ${description}"
    else
        FAIL=$((FAIL + 1))
        echo "FAIL: ${description}"
        echo "      expected status ${want_status}${want_text:+ containing: ${want_text}}"
        echo "      got status ${STATUS}, body: ${BODY}"
    fi
}

# ---------------------------------------------------------------------------
# Session 1: a fresh data file
# ---------------------------------------------------------------------------
mkdir -p "${DATA_DIR}"
start_server || exit 1

request GET /api/health
expect "health check responds" 200 '"status":"ok"'

request GET /api/meta
expect "meta lists all 9 categories including Other" 200 '"categories":["Electronics","Keys","Wallet","Bag","Clothing","Books and Notes","ID Card","Water Bottle","Other"]'
expect "meta lists types" 200 '"types":["Lost","Found"]'
expect "meta lists statuses" 200 '"statuses":["Active","Returned","Closed"]'
expect "meta reports the server date and time zone" 200 '"today":"'

request GET /
expect "website home page is served at /" 200 "<!DOCTYPE html>"

request GET /pages/browse.html
expect "browse page is served" 200 "<title>"

request GET /css/style.css
expect "stylesheet is served" 200 ":root"

request GET /js/api.js
expect "JavaScript module is served" 200 "export"

request GET /no-such-page.html
expect "unknown website path returns plain 404" 404 "Page not found."

LOST_WALLET='{"name":"Black wallet","category":"Wallet","description":"Leather bifold with a student card","location":"Library, 2nd floor","date":"2020-05-10","type":"Lost","contact":"student@example.edu"}'
FOUND_KEYS='{"name":"Keys on a red lanyard","category":"Keys","description":"Three keys and a blue fob","location":"Room 204","date":"2020-05-11","type":"Found","contact":"finder@example.edu"}'
COMMA_ITEM='{"name":"Blue bag","category":"Bag","description":"Has a comma, and \"quotes\"","location":"Cafe","date":"2020-05-12","type":"Lost","contact":"a@example.edu"}'  # single quotes keep the \" escapes for JSON

request POST /api/items "${LOST_WALLET}"
expect "create lost report returns 201 with ID 1 and status Active" 201 '"id":1'
expect "new report has status Active" 201 '"status":"Active"'

request POST /api/items "${FOUND_KEYS}"
expect "create found report returns 201 with ID 2" 201 '"id":2'

request POST /api/items "${COMMA_ITEM}"
expect "description with commas and quotes is accepted" 201 '"id":3'

request POST /api/items '{"category":"Keys","description":"x","location":"y","date":"2020-01-01","type":"Found","contact":"c"}'
expect "missing name is rejected with 400" 400 "Name is required."

request POST /api/items '{"name":"Keys","category":"Keys","description":"x","location":"y","date":"2021-02-29","type":"Found","contact":"c"}'
expect "impossible date 2021-02-29 is rejected" 400 "is not a real calendar date"

request POST /api/items '{"name":"Keys","category":"Keys","description":"x","location":"y","date":"2099-12-31","type":"Found","contact":"c"}'
expect "future date is rejected" 400 "Date cannot be in the future."

request POST /api/items '{"name":"Keys","category":"Keys","description":"x","location":"y","date":"31/12/2020","type":"Found","contact":"c"}'
expect "date in the wrong format is rejected" 400 "Date must use the format YYYY-MM-DD."

request POST /api/items '{"name":"Keys","category":"Keys","description":"x","location":"y","date":"2020-01-01","type":"Stolen","contact":"c"}'
expect "type other than Lost or Found is rejected" 400 "Type must be either Lost or Found."

request POST /api/items '{"name":"Keys","category":"Unicorn","description":"x","location":"y","date":"2020-01-01","type":"Found","contact":"c"}'
expect "unknown category is rejected" 400 "Category must be one of the listed categories."

request POST /api/items '{"name":'
expect "malformed JSON body is rejected" 400 "valid JSON"

request POST /api/items '{"name":42,"category":"Keys","description":"x","location":"y","date":"2020-01-01","type":"Found","contact":"c"}'
expect "non-text field is rejected" 400 "name must be text."

request GET /api/items
expect "list returns all 3 records" 200 '"count":3,'

request GET "/api/items?keyword=WALLET"
expect "keyword search is case-insensitive" 200 '"count":1,'

request GET "/api/items?keyword=lanyard"
expect "keyword search matches the name" 200 '"count":1,'

request GET "/api/items?keyword=blue%20fob"
expect "keyword search matches the description" 200 '"count":1,'

request GET "/api/items?type=Found"
expect "type filter returns only Found reports" 200 '"count":1,'

request GET "/api/items?category=Keys"
expect "category filter works" 200 '"count":1,'

request GET "/api/items?status=Active"
expect "status filter returns Active reports" 200 '"count":3,'

request GET "/api/items?keyword=zzzz"
expect "search with no matches returns an empty list" 200 '"items":[]'

request GET "/api/items?type=Stolen"
expect "invalid type filter is rejected" 400 "Type filter must be Lost or Found."

request GET "/api/items?category=Unicorn"
expect "invalid category filter is rejected" 400 "Unknown category"

request GET "/api/items?status=Pending"
expect "invalid status filter is rejected" 400 "Status filter must be"

request GET /api/items/1
expect "get record by ID" 200 '"name":"Black wallet"'

request GET /api/items/999
expect "unknown ID returns 404" 404 "No record exists with ID 999."

request GET /api/items/abc
expect "non-numeric ID returns 400" 400 "positive whole number"

request GET /api/items/0
expect "ID zero returns 400" 400 "positive whole number"

request PUT /api/items/1/status '{"status":"Returned"}'
expect "status update to Returned succeeds" 200 '"status":"Returned"'

request PUT /api/items/1/status '{"status":"Pending"}'
expect "invalid status value is rejected" 400 "Status must be Active, Returned, or Closed."

request PUT /api/items/1/status '{"status":"Closed"'
expect "malformed status body is rejected" 400 "valid JSON"

request PUT /api/items/1/status '{}'
expect "missing status field is rejected" 400 "Status must be Active, Returned, or Closed."

request PUT /api/items/999/status '{"status":"Closed"}'
expect "status update for unknown ID returns 404" 404 "No record exists with ID 999."

request GET /api/no-such-route
expect "unknown route returns JSON 404" 404 "No such API route."

LINES=$(wc -l < "${DATA_FILE}" | tr -d ' ')
if [ "${LINES}" = "4" ]; then
    PASS=$((PASS + 1)); echo "PASS: data file has a header and 3 records"
else
    FAIL=$((FAIL + 1)); echo "FAIL: data file should have 4 lines, has ${LINES}"
fi

if grep -qF '"Has a comma, and ""quotes"""' "${DATA_FILE}"; then
    PASS=$((PASS + 1)); echo "PASS: comma and quote text is escaped in the data file"
else
    FAIL=$((FAIL + 1)); echo "FAIL: comma and quote text is not escaped correctly in the data file"
fi

# ---------------------------------------------------------------------------
# Session 2: restart the server and check persistence
# ---------------------------------------------------------------------------
stop_server
start_server || exit 1

request GET /api/items
expect "records reload after restart" 200 '"count":3,'
expect "status change survives restart" 200 '"status":"Returned"'

request POST /api/items '{"name":"Umbrella","category":"Other","description":"Black compact umbrella","location":"Bus stop","date":"2020-06-01","type":"Found","contact":"f@example.edu"}'
expect "IDs continue after restart (ID 4, not reused)" 201 '"id":4'

request GET /api/health
expect "health reports 4 records after restart" 200 '"records":4'

# ---------------------------------------------------------------------------
# Session 3: simulated save failure (data folder removed while running)
# ---------------------------------------------------------------------------
rm -rf "${DATA_DIR}"

request POST /api/items '{"name":"Phone","category":"Electronics","description":"Cracked screen","location":"Gym","date":"2020-06-02","type":"Lost","contact":"s@example.edu"}'
expect "failed save returns 500" 500 "could not be saved to disk"

request GET /api/items
expect "failed save is rolled back (still 4 records)" 200 '"count":4,'

stop_server

# ---------------------------------------------------------------------------
# Session 3: demo time zone (Asia/Tashkent), path traversal, unsupported
# methods, parallel writes, and the 100-record storage limit
# ---------------------------------------------------------------------------
mkdir -p "${WORK}/tz"
DATA_FILE="${WORK}/tz/items.csv"
export TZ=Asia/Tashkent
start_server || exit 1
unset TZ

if grep -q "TZ setting: Asia/Tashkent" "${WORK}/server.log"; then
    PASS=$((PASS + 1)); echo "PASS: startup output reports the configured TZ setting"
else
    FAIL=$((FAIL + 1)); echo "FAIL: startup output does not show TZ setting"; cat "${WORK}/server.log"
fi
if grep -q "+05 +0500" "${WORK}/server.log"; then
    PASS=$((PASS + 1)); echo "PASS: startup output reports the Asia/Tashkent offset"
else
    FAIL=$((FAIL + 1)); echo "FAIL: startup output does not show the Asia/Tashkent offset"
fi

TASHKENT_TODAY=$(TZ=Asia/Tashkent date +%Y-%m-%d)
TASHKENT_TOMORROW=$(python3 -c 'import datetime; from zoneinfo import ZoneInfo; print((datetime.datetime.now(ZoneInfo("Asia/Tashkent")).date() + datetime.timedelta(days=1)).isoformat())')
request GET /api/meta
expect "meta reports the Asia/Tashkent offset" 200 '"timezone":"+05 +0500"'
expect "meta today is the Asia/Tashkent date" 200 "\"today\":\"${TASHKENT_TODAY}\""

request POST /api/items "{\"name\":\"Tomorrow\",\"category\":\"Keys\",\"description\":\"Future\",\"location\":\"Hall\",\"date\":\"${TASHKENT_TOMORROW}\",\"type\":\"Found\",\"contact\":\"x@example.edu\"}"
expect "tomorrow in Asia/Tashkent is rejected as a future date" 400 "Date cannot be in the future."

request POST /api/items "{\"name\":\"Today\",\"category\":\"Keys\",\"description\":\"Today\",\"location\":\"Hall\",\"date\":\"${TASHKENT_TODAY}\",\"type\":\"Found\",\"contact\":\"x@example.edu\"}"
expect "today in Asia/Tashkent is accepted" 201 '"id":1'

# Path traversal. curl --path-as-is keeps "../" and encoded slashes unchanged.
echo "OUTSIDE-SECRET" > "${WORK}/outside.txt"
ENC_WORK="${WORK//\//%2F}"
TRAVERSAL_PATHS=(
    "/../..${WORK}/outside.txt"
    "/..%2F..${ENC_WORK}%2Foutside.txt"
    "/%2e%2e/%2e%2e${ENC_WORK}/outside.txt"
    "/css/../../..${WORK}/outside.txt"
    "/css/%2e%2e/%2e%2e/%2e%2e${ENC_WORK}/outside.txt"
    "/pages/..%5C..%5C..${ENC_WORK}%5Coutside.txt"
    "/%00index.html"
    "//etc/passwd"
)
for path in "${TRAVERSAL_PATHS[@]}"; do
    RAW_CODE=$(curl -s --path-as-is -o "${WORK}/raw.out" -w '%{http_code}' "${BASE}${path}")
    RAW_BODY=$(cat "${WORK}/raw.out")
    if [ "${RAW_CODE}" = "404" ] && [[ "${RAW_BODY}" != *OUTSIDE-SECRET* ]] && [[ "${RAW_BODY}" != *root:* ]]; then
        PASS=$((PASS + 1)); echo "PASS: path traversal refused: ${path}"
    else
        FAIL=$((FAIL + 1)); echo "FAIL: path traversal not refused (HTTP ${RAW_CODE}): ${path}"
    fi
done

request DELETE /api/items
expect "DELETE on the collection is refused with 405" 405 "does not accept that method"
request GET /api/items
expect "records are unchanged after an unsupported DELETE" 200 '"count":1,'

# Parallel writes: every request must succeed and every ID must be unique.
PAR_PIDS=()
for i in $(seq 1 20); do
    curl -s -o "${WORK}/par.${i}" -w '%{http_code}' -X POST -H 'Content-Type: application/json' \
        -d "{\"name\":\"Parallel ${i}\",\"category\":\"Other\",\"description\":\"Concurrent\",\"location\":\"Hall\",\"date\":\"2020-01-01\",\"type\":\"Found\",\"contact\":\"p@example.edu\"}" \
        "${BASE}/api/items" > "${WORK}/par.${i}.code" &
    PAR_PIDS+=("$!")
done
wait "${PAR_PIDS[@]}"
PAR_OK=$(for f in "${WORK}"/par.*.code; do cat "${f}"; echo; done | grep -c '^201$')
if [ "${PAR_OK}" = "20" ]; then
    PASS=$((PASS + 1)); echo "PASS: 20 parallel creates all return 201"
else
    FAIL=$((FAIL + 1)); echo "FAIL: only ${PAR_OK} of 20 parallel creates returned 201"
fi
request GET /api/items
expect "21 records after the parallel creates" 200 '"count":21,'
DUPLICATE_IDS=$(printf '%s' "${BODY}" | grep -o '"id":[0-9]*' | sort | uniq -d)
if [ -z "${DUPLICATE_IDS}" ]; then
    PASS=$((PASS + 1)); echo "PASS: parallel creates produced unique IDs"
else
    FAIL=$((FAIL + 1)); echo "FAIL: duplicate IDs: ${DUPLICATE_IDS}"
fi

# Fill to the 100-record limit, then check the storage-full response and persistence at the limit.
for i in $(seq 1 79); do
    curl -s -o /dev/null -X POST -H 'Content-Type: application/json' \
        -d "{\"name\":\"Fill ${i}\",\"category\":\"Other\",\"description\":\"Fill\",\"location\":\"Hall\",\"date\":\"2020-01-02\",\"type\":\"Lost\",\"contact\":\"f@example.edu\"}" \
        "${BASE}/api/items"
done
request GET /api/health
expect "health reports exactly 100 records at the limit" 200 '"records":100'
request POST /api/items '{"name":"Over limit","category":"Other","description":"x","location":"Hall","date":"2020-01-03","type":"Lost","contact":"x@example.edu"}'
expect "a 101st record is refused with HTTP 507" 507 "Storage is full."
request GET /api/health
expect "still 100 records after the refused create" 200 '"records":100'

stop_server
start_server || exit 1
request GET /api/health
expect "100 records survive a restart at the limit" 200 '"records":100'
stop_server

# ---------------------------------------------------------------------------
# Session 4: unsupported methods get 405 with an Allow header; symbolic links
# in the frontend folder are refused at startup and per request
# ---------------------------------------------------------------------------

# raw_check DESCRIPTION METHOD PATH EXPECTED_STATUS EXPECTED_ALLOW
# EXPECTED_ALLOW is compared with the Allow header exactly. An empty value means "no Allow header".
raw_check() {
    local description="$1" method="$2" path="$3" want_status="$4" want_allow="${5:-}"
    local headers="${WORK}/headers.txt"
    local body="${WORK}/body.txt"
    local code allow
    code=$(curl -s -X "${method}" -D "${headers}" -o "${body}" -w '%{http_code}' "${BASE}${path}")
    allow=$(grep -i '^allow:' "${headers}" | tr -d '\r' | sed 's/^[Aa][Ll][Ll][Oo][Ww]: *//')
    if [ "${code}" = "${want_status}" ] && [ "${allow}" = "${want_allow}" ]; then
        PASS=$((PASS + 1)); echo "PASS: ${description}"
    else
        FAIL=$((FAIL + 1)); echo "FAIL: ${description}"
        echo "      expected HTTP ${want_status}, Allow '${want_allow}'"
        echo "      got HTTP ${code}, Allow '${allow}', body: $(head -c 200 "${body}")"
    fi
}

mkdir -p "${WORK}/methods"
DATA_FILE="${WORK}/methods/items.csv"
start_server || exit 1

raw_check "DELETE on /api/items is 405, Allow: GET, HEAD, POST" DELETE /api/items 405 "GET, HEAD, POST"
raw_check "POST on /api/health is 405, Allow: GET, HEAD" POST /api/health 405 "GET, HEAD"
raw_check "PUT on /api/meta is 405, Allow: GET, HEAD" PUT /api/meta 405 "GET, HEAD"
raw_check "PUT on /api/items/1 is 405, Allow: GET, HEAD" PUT /api/items/1 405 "GET, HEAD"
raw_check "DELETE on /api/items/1 is 405, Allow: GET, HEAD" DELETE /api/items/1 405 "GET, HEAD"
raw_check "GET on /api/items/1/status is 405, Allow: PUT" GET /api/items/1/status 405 "PUT"
raw_check "POST on /api/items/1/status is 405, Allow: PUT" POST /api/items/1/status 405 "PUT"
raw_check "OPTIONS on /api/items is 405, Allow: GET, HEAD, POST" OPTIONS /api/items 405 "GET, HEAD, POST"
raw_check "POST on a website file is 405, Allow: GET, HEAD" POST /index.html 405 "GET, HEAD"
raw_check "DELETE on a stylesheet is 405, Allow: GET, HEAD" DELETE /css/style.css 405 "GET, HEAD"
raw_check "DELETE on an unknown API address is a JSON 404 without Allow" DELETE /api/nope 404 ""
raw_check "GET on an API address with a trailing slash is a 404 without Allow" GET /api/items/ 404 ""
raw_check "DELETE on an unknown website path is a 404 without Allow" DELETE /missing.html 404 ""
raw_check "GET on an unknown website path is a 404 without Allow" GET /missing.html 404 ""
raw_check "GET on an existing record ID that is missing keeps its specific 404" GET /api/items/999 404 ""

request GET /api/items/999
expect "missing record message is still specific" 404 "No record exists with ID 999."
request GET /api/nope
expect "unknown API address returns a JSON 404" 404 "No such API route."

HEAD_CODE=$(curl -s -I -o /dev/null -w '%{http_code}' "${BASE}/api/meta")
if [ "${HEAD_CODE}" = "200" ]; then
    PASS=$((PASS + 1)); echo "PASS: HEAD on /api/meta is 200"
else
    FAIL=$((FAIL + 1)); echo "FAIL: HEAD on /api/meta returned ${HEAD_CODE}"
fi
HEAD_CODE=$(curl -s -I -o /dev/null -w '%{http_code}' "${BASE}/index.html")
if [ "${HEAD_CODE}" = "200" ]; then
    PASS=$((PASS + 1)); echo "PASS: HEAD on a website file is 200"
else
    FAIL=$((FAIL + 1)); echo "FAIL: HEAD on a website file returned ${HEAD_CODE}"
fi

stop_server

# Symbolic links. A copy of the frontend is used so the real folder is never changed.
mkdir -p "${WORK}/outside-dir"
echo "OUTSIDE-SECRET" > "${WORK}/outside-dir/secret.txt"

rm -rf "${WORK}/fe-link"
cp -R "${FRONTEND}" "${WORK}/fe-link"
ln -s "${WORK}/outside.txt" "${WORK}/fe-link/css/leak.css"
"${BIN}" "${PORT}" "${WORK}/methods/link-file.csv" "${WORK}/fe-link" > "${WORK}/link-file.log" 2>&1
LINK_CODE=$?
if [ "${LINK_CODE}" -ne 0 ] && grep -q "symbolic links" "${WORK}/link-file.log" && grep -q "css/leak.css" "${WORK}/link-file.log"; then
    PASS=$((PASS + 1)); echo "PASS: startup refuses a frontend folder containing a symbolic link to a file"
else
    FAIL=$((FAIL + 1)); echo "FAIL: symbolic link to a file was not refused at startup (exit ${LINK_CODE})"; cat "${WORK}/link-file.log"
fi

rm -f "${WORK}/fe-link/css/leak.css"
ln -s "${WORK}/outside-dir" "${WORK}/fe-link/linkdir"
"${BIN}" "${PORT}" "${WORK}/methods/link-dir.csv" "${WORK}/fe-link" > "${WORK}/link-dir.log" 2>&1
LINK_CODE=$?
if [ "${LINK_CODE}" -ne 0 ] && grep -q "symbolic links" "${WORK}/link-dir.log" && grep -q "linkdir" "${WORK}/link-dir.log"; then
    PASS=$((PASS + 1)); echo "PASS: startup refuses a frontend folder containing a symbolic link to a folder"
else
    FAIL=$((FAIL + 1)); echo "FAIL: symbolic link to a folder was not refused at startup (exit ${LINK_CODE})"; cat "${WORK}/link-dir.log"
fi

# Links created while the server is running are refused per request.
rm -rf "${WORK}/fe-run"
cp -R "${FRONTEND}" "${WORK}/fe-run"
FRONTEND="${WORK}/fe-run"
DATA_FILE="${WORK}/methods/run.csv"
start_server || exit 1
ln -s "${WORK}/outside.txt" "${WORK}/fe-run/css/leak.css"
ln -s "${WORK}/outside-dir" "${WORK}/fe-run/linkdir"

RAW_CODE=$(curl -s --path-as-is -o "${WORK}/raw.out" -w '%{http_code}' "${BASE}/css/leak.css")
if [ "${RAW_CODE}" = "404" ] && ! grep -q OUTSIDE-SECRET "${WORK}/raw.out"; then
    PASS=$((PASS + 1)); echo "PASS: a file symbolic link created at runtime is not served"
else
    FAIL=$((FAIL + 1)); echo "FAIL: runtime file symbolic link served (HTTP ${RAW_CODE})"
fi
RAW_CODE=$(curl -s --path-as-is -o "${WORK}/raw.out" -w '%{http_code}' "${BASE}/linkdir/secret.txt")
if [ "${RAW_CODE}" = "404" ] && ! grep -q OUTSIDE-SECRET "${WORK}/raw.out"; then
    PASS=$((PASS + 1)); echo "PASS: a folder symbolic link created at runtime is not followed"
else
    FAIL=$((FAIL + 1)); echo "FAIL: runtime folder symbolic link followed (HTTP ${RAW_CODE})"
fi
request GET /css/style.css
expect "normal files are still served while links exist" 200 ":root"
stop_server
FRONTEND="${PROJECT_ROOT}/frontend"

# ---------------------------------------------------------------------------
# Cyrillic keyword search: upper and lower case must give the same results.
# Uses its own data file, so the counts above are not affected.
# ---------------------------------------------------------------------------
mkdir -p "${WORK}/cyrillic"
DATA_FILE="${WORK}/cyrillic/items.csv"
start_server

request POST /api/items '{"name":"Кошелёк чёрный","category":"Wallet","description":"Кожаный, с читательским билетом","location":"Библиотека","date":"2026-11-20","type":"Lost","contact":"student@example.edu"}'
expect "Cyrillic wallet report is created (Lost)" 201 '"type":"Lost"'
request POST /api/items '{"name":"Қалам ва ҳужжат","category":"Other","description":"Ўқув дафтари ва ғилоф","location":"Room 12","date":"2026-11-21","type":"Found","contact":"finder@example.edu"}'
expect "Uzbek Cyrillic report is created (Found)" 201 '"type":"Found"'
request POST /api/items '{"name":"Black wallet","category":"Wallet","description":"Leather bifold","location":"Gym","date":"2026-11-22","type":"Lost","contact":"black@example.edu"}'
expect "English report is created (Lost)" 201 '"type":"Lost"'

# expect_search DESCRIPTION KEYWORD [EXTRA_QUERY_ARG] EXPECTED_COUNT
# Sends a real search with the keyword percent-encoded and checks the returned count.
expect_search() {
    local description="$1"
    local keyword="$2"
    local extra="${3:-}"
    local want="${4:-}"
    if [ -z "${want}" ]; then
        want="${extra}"
        extra=""
    fi
    local args=(-s -G --data-urlencode "keyword=${keyword}")
    if [ -n "${extra}" ]; then
        args+=(--data-urlencode "${extra}")
    fi
    local body
    body=$(curl "${args[@]}" "${BASE}/api/items")
    if [[ "${body}" == *"\"count\":${want},"* ]]; then
        PASS=$((PASS + 1)); echo "PASS: ${description}"
    else
        FAIL=$((FAIL + 1)); echo "FAIL: ${description} (expected count ${want})"; echo "      body: ${body}"
    fi
}

expect_search "Cyrillic keyword in capitals finds the wallet" "КОШЕЛЁК" 1
expect_search "Cyrillic keyword in lower case finds the wallet" "кошелёк" 1
expect_search "Cyrillic keyword with a capital first letter finds the wallet" "Кошелёк" 1
expect_search "Cyrillic keyword matches part of a word" "ошелё" 1
expect_search "Russian ё is matched in both cases" "ЧЁРНЫЙ" 1
expect_search "Cyrillic keyword with е instead of ё finds nothing" "кошелек" 0
expect_search "Uzbek Қ is matched in lower case" "қалам" 1
expect_search "Uzbek Қ is matched in capitals" "ҚАЛАМ" 1
expect_search "Uzbek Ҳ is matched in lower case" "ҳужжат" 1
expect_search "Uzbek Ў is matched in lower case" "ўқув" 1
expect_search "Uzbek Ў is matched in capitals" "ЎҚУВ" 1
expect_search "Uzbek Ғ is matched in lower case" "ғилоф" 1
expect_search "Cyrillic keyword matches the description" "читательским" 1
expect_search "English keyword still matches in lower case" "wallet" 1
expect_search "English keyword still matches in capitals" "WALLET" 1
expect_search "English description still matches in capitals" "LEATHER" 1
expect_search "Unknown Cyrillic word finds nothing" "мешок" 0
expect_search "Cyrillic keyword with type filter Lost" "кошелёк" "type=Lost" 1
expect_search "Cyrillic keyword with type filter Found finds nothing" "кошелёк" "type=Found" 0
expect_search "Cyrillic keyword with category filter Wallet" "кошелёк" "category=Wallet" 1
expect_search "Cyrillic keyword with category filter Keys finds nothing" "кошелёк" "category=Keys" 0
expect_search "Uzbek keyword with status filter Active" "ҳужжат" "status=Active" 1
expect_search "Empty keyword returns all records" "" 3
stop_server
DATA_FILE="${WORK}/data/items.csv"

# ---------------------------------------------------------------------------
# Length limits are counted in characters (UTF-16 code units, as the browser's
# maxlength counts them), not bytes. Uses its own data file.
# ---------------------------------------------------------------------------

# rep TEXT COUNT: prints TEXT repeated COUNT times.
rep() {
    local out=""
    local i
    for ((i = 0; i < $2; i++)); do
        out+="$1"
    done
    printf '%s' "$out"
}

# lost_json NAME DESCRIPTION LOCATION CONTACT: a valid Lost report with those text fields.
lost_json() {
    printf '{"name":"%s","category":"Wallet","description":"%s","location":"%s","date":"2026-11-20","type":"Lost","contact":"%s"}' \
        "$1" "$2" "$3" "$4"
}

CYR_LETTER="ж"       # 2 bytes in UTF-8, 1 character
EMOJI=$'\xF0\x9F\x98\x80'  # 4 bytes in UTF-8, 2 UTF-16 code units (80 units = 40 emoji)
mkdir -p "${WORK}/lengths"
DATA_FILE="${WORK}/lengths/items.csv"
start_server

GOOD_DESC="Leather bifold"
GOOD_LOC="Library"
GOOD_CONTACT="student@example.edu"

request POST /api/items "$(lost_json "$(rep "${CYR_LETTER}" 80)" "${GOOD_DESC}" "${GOOD_LOC}" "${GOOD_CONTACT}")"
expect "80 Cyrillic letters (160 bytes) is accepted as a name" 201 '"status":"Active"'
request POST /api/items "$(lost_json "$(rep "${CYR_LETTER}" 81)" "${GOOD_DESC}" "${GOOD_LOC}" "${GOOD_CONTACT}")"
expect "81 Cyrillic letters is refused as a name" 400 "Name must be 80 characters or fewer."
request POST /api/items "$(lost_json "$(rep "${EMOJI}" 40)" "${GOOD_DESC}" "${GOOD_LOC}" "${GOOD_CONTACT}")"
expect "40 emoji (80 UTF-16 units) is accepted as a name" 201 '"status":"Active"'
request POST /api/items "$(lost_json "$(rep "${EMOJI}" 41)" "${GOOD_DESC}" "${GOOD_LOC}" "${GOOD_CONTACT}")"
expect "41 emoji (82 UTF-16 units) is refused as a name" 400 "Name must be 80 characters or fewer."
request POST /api/items "$(lost_json "a$(rep "${CYR_LETTER}" 79)" "${GOOD_DESC}" "${GOOD_LOC}" "${GOOD_CONTACT}")"
expect "mixed text of 80 characters (English plus Cyrillic) is accepted" 201 '"status":"Active"'
request POST /api/items "$(lost_json "a$(rep "${CYR_LETTER}" 80)" "${GOOD_DESC}" "${GOOD_LOC}" "${GOOD_CONTACT}")"
expect "mixed text of 81 characters is refused" 400 "Name must be 80 characters or fewer."
request POST /api/items "$(lost_json "Uzbek limit" "$(rep "ҳ" 500)" "${GOOD_LOC}" "${GOOD_CONTACT}")"
expect "500 Uzbek letters is accepted as a description" 201 '"status":"Active"'
request POST /api/items "$(lost_json "Uzbek over" "$(rep "ҳ" 501)" "${GOOD_LOC}" "${GOOD_CONTACT}")"
expect "501 Uzbek letters is refused as a description" 400 "Description must be 500 characters or fewer."
request POST /api/items "$(lost_json "Location limit" "${GOOD_DESC}" "$(rep "ё" 120)" "${GOOD_CONTACT}")"
expect "120 Cyrillic letters is accepted as a location" 201 '"status":"Active"'
request POST /api/items "$(lost_json "Location over" "${GOOD_DESC}" "$(rep "ё" 121)" "${GOOD_CONTACT}")"
expect "121 Cyrillic letters is refused as a location" 400 "Location must be 120 characters or fewer."
request POST /api/items "$(lost_json "Contact limit" "${GOOD_DESC}" "${GOOD_LOC}" "$(rep "ж" 120)")"
expect "120 Cyrillic letters is accepted as contact information" 201 '"status":"Active"'
request POST /api/items "$(lost_json "Contact over" "${GOOD_DESC}" "${GOOD_LOC}" "$(rep "ж" 121)")"
expect "121 Cyrillic letters is refused as contact information" 400 "Contact information must be 120 characters or fewer."

request GET /api/items
expect "six boundary records are stored (the refused ones are not)" 200 '"count":6,'
expect "the 80-letter Cyrillic name is stored unchanged" 200 "$(rep "${CYR_LETTER}" 80)"

# Malformed UTF-8 never reaches validation: the JSON parser refuses it first.
BAD_BYTE_BODY=$'{"name":"Black \xff wallet","category":"Wallet","description":"Leather","location":"Library","date":"2026-11-20","type":"Lost","contact":"student@example.edu"}'
request POST /api/items "${BAD_BYTE_BODY}"
expect "a raw 0xFF byte in a name is refused with 400" 400 "valid JSON"
OVERLONG_BODY=$'{"name":"Black \xc0\x80 wallet","category":"Wallet","description":"Leather","location":"Library","date":"2026-11-20","type":"Lost","contact":"student@example.edu"}'
request POST /api/items "${OVERLONG_BODY}"
expect "an overlong UTF-8 sequence in a name is refused with 400" 400 "valid JSON"
TRUNCATED_BODY=$'{"name":"Wallet \xd0","category":"Wallet","description":"Leather","location":"Library","date":"2026-11-20","type":"Lost","contact":"student@example.edu"}'
request POST /api/items "${TRUNCATED_BODY}"
expect "a cut-off Cyrillic letter in a name is refused with 400" 400 "valid JSON"
SURROGATE_BODY='{"name":"Wallet \ud800","category":"Wallet","description":"Leather","location":"Library","date":"2026-11-20","type":"Lost","contact":"student@example.edu"}'
request POST /api/items "${SURROGATE_BODY}"
expect "a lone surrogate escape in a name is refused with 400" 400 "valid JSON"
request GET /api/items
expect "malformed names are not stored (still 6 records)" 200 '"count":6,'
stop_server
DATA_FILE="${WORK}/data/items.csv"

# ---------------------------------------------------------------------------
# Startup checks: the server must refuse bad storage files and bad ports
# ---------------------------------------------------------------------------
mkdir -p "${WORK}/badheader"
printf 'name,other\n1,Something\n' > "${WORK}/badheader/items.csv"
"${BIN}" "${PORT}" "${WORK}/badheader/items.csv" > "${WORK}/bad.log" 2>&1
BAD_CODE=$?
if [ "${BAD_CODE}" -ne 0 ] && grep -q "Startup failed" "${WORK}/bad.log" \
   && [ "$(cat "${WORK}/badheader/items.csv")" = "$(printf 'name,other\n1,Something')" ]; then
    PASS=$((PASS + 1)); echo "PASS: server refuses to start on a wrong header and leaves the file unchanged"
else
    FAIL=$((FAIL + 1)); echo "FAIL: bad header startup (exit ${BAD_CODE})"; cat "${WORK}/bad.log"
fi

"${BIN}" 99999 "${WORK}/other.csv" > "${WORK}/port.log" 2>&1
PORT_CODE=$?
if [ "${PORT_CODE}" -ne 0 ] && grep -q "Invalid port" "${WORK}/port.log"; then
    PASS=$((PASS + 1)); echo "PASS: invalid port number is rejected at startup"
else
    FAIL=$((FAIL + 1)); echo "FAIL: invalid port was not rejected (exit ${PORT_CODE})"
fi

mkdir -p "${WORK}/nofrontend"
"${BIN}" "${PORT}" "${WORK}/other.csv" "${WORK}/nofrontend" > "${WORK}/fe.log" 2>&1
FE_CODE=$?
if [ "${FE_CODE}" -ne 0 ] && grep -q "frontend not found" "${WORK}/fe.log"; then
    PASS=$((PASS + 1)); echo "PASS: server refuses to start when the frontend folder is missing"
else
    FAIL=$((FAIL + 1)); echo "FAIL: missing frontend was not reported (exit ${FE_CODE})"
fi

echo
echo "API tests passed: ${PASS}"
echo "API tests failed: ${FAIL}"
[ "${FAIL}" -eq 0 ]
