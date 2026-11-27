#!/usr/bin/env python3
"""Browser tests for the Campus Lost & Found frontend.

Starts the real C++ server (which also serves the frontend), then drives the
pages in headless Chrome with Playwright. Nothing is mocked except one
clearly labelled case that rewrites a request in transit to trigger a backend
400 error. Screenshots are saved to tests/screenshots/.

Usage: python3 tests/browser_test.py [port]
Requires: Python playwright and a Chrome at CHROME_PATH (default /usr/bin/google-chrome).
"""

import datetime
import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

from zoneinfo import ZoneInfo

from playwright.sync_api import expect, sync_playwright

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SERVER = os.path.join(ROOT, "build", "campus_lost_found_server")
FRONTEND = os.path.join(ROOT, "frontend")
SHOTS = os.path.join(ROOT, "tests", "screenshots")
CHROME_PATH = os.environ.get("CHROME_PATH", "/usr/bin/google-chrome")
DEMO_TZ = "Asia/Tashkent"
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 18090
BASE = f"http://127.0.0.1:{PORT}"

passed = 0
failed = []


def check(name, condition, detail=""):
    global passed
    if condition:
        passed += 1
        print(f"PASS: {name}")
    else:
        failed.append(name)
        print(f"FAIL: {name} {detail}")


def api(method, path, body=None):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(BASE + path, data=data, method=method,
                                 headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=5) as resp:
            return resp.status, json.loads(resp.read() or b"{}")
    except urllib.error.HTTPError as err:
        return err.code, json.loads(err.read() or b"{}")


def wait_for_server(timeout=10):
    end = time.time() + timeout
    while time.time() < end:
        try:
            with urllib.request.urlopen(BASE + "/api/health", timeout=1):
                return True
        except Exception:
            time.sleep(0.1)
    return False


def start_server(data_dir):
    data_file = os.path.join(data_dir, "items.csv")
    # The demo runs in Asia/Tashkent. Set it explicitly so the result never depends on this machine's zone.
    env = dict(os.environ, TZ=DEMO_TZ)
    proc = subprocess.Popen([SERVER, str(PORT), data_file, FRONTEND],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)
    if not wait_for_server():
        proc.kill()
        raise SystemExit("Server did not start")
    return proc


def stop_server(proc):
    if proc and proc.poll() is None:
        proc.send_signal(signal.SIGTERM)
        proc.wait(timeout=5)


def no_horizontal_overflow(page):
    return page.evaluate("() => document.documentElement.scrollWidth <= window.innerWidth + 1")


def main():
    if not os.path.exists(SERVER):
        raise SystemExit("Build the server first: cmake --build build")
    os.makedirs(SHOTS, exist_ok=True)
    data_dir = tempfile.mkdtemp(prefix="lf-browser-")
    server = start_server(data_dir)
    js_errors = []

    try:
        with sync_playwright() as p:
            browser = p.chromium.launch(executable_path=CHROME_PATH, headless=True,
                                        args=["--no-sandbox"])
            context = browser.new_context(viewport={"width": 1280, "height": 900})
            page = context.new_page()
            page.on("pageerror", lambda err: js_errors.append(str(err)))
            # Console errors from the deliberate 400, 507 and stopped-server cases are expected.
            expected_console = ("status of 400", "status of 507", "ERR_CONNECTION_REFUSED", "status of 404")
            page.on("console", lambda msg: js_errors.append(msg.text)
                    if msg.type == "error" and not any(s in msg.text for s in expected_console)
                    else None)
            # Only the unknown-ID request (/api/items/999) may return 404. Any other 404 is a bug.
            page.on("response", lambda resp: js_errors.append(f"404 for {resp.url}")
                    if resp.status == 404 and not resp.url.endswith("/api/items/999") else None)

            # 1. Home page and navigation.
            page.goto(BASE + "/")
            expect(page.locator("h1")).to_contain_text("Lost something")
            expect(page.locator("#latest-list")).to_contain_text("No reports yet")
            check("home shows empty state with no records", True)

            page.locator("header nav").get_by_role("link", name="Browse").click()
            expect(page).to_have_url(BASE + "/pages/browse.html")
            page.locator("header nav").get_by_role("link", name="Report lost").click()
            expect(page).to_have_url(BASE + "/pages/report-lost.html")
            page.locator("header nav").get_by_role("link", name="Report found").click()
            expect(page).to_have_url(BASE + "/pages/report-found.html")
            page.locator("header nav").get_by_role("link", name="Browse").click()
            expect(page).to_have_url(BASE + "/pages/browse.html")
            check("header navigation links reach all four pages", True)

            # 2. Category dropdown matches the backend list exactly.
            meta_status, meta = api("GET", "/api/meta")
            page.goto(BASE + "/pages/report-lost.html")
            expect(page.locator("#category option").nth(1)).to_have_text(meta["categories"][0])
            options = page.locator("form[data-report-type] select[name=category] option").all_inner_texts()
            check("category dropdown matches backend list",
                  options[1:] == meta["categories"], f"{options[1:]} vs {meta['categories']}")
            check("exactly nine categories including Other",
                  len(meta["categories"]) == 9 and meta["categories"][-1] == "Other")

            # 3. Empty submit shows errors and focuses the summary.
            page.locator("button[type=submit]").click()
            expect(page.locator("#form-summary")).to_have_class("form-summary show")
            check("empty lost form shows summary", page.locator("#form-summary").is_visible())
            check("required field marked invalid",
                  page.locator("#name").get_attribute("aria-invalid") == "true")
            check("error text shown for name",
                  "required" in page.locator("#name-error").inner_text().lower())
            page.screenshot(path=os.path.join(SHOTS, "lost_form_errors.png"), full_page=True)

            # 4. Valid lost report saves and shows the success panel.
            page.locator("#name").fill("Blue water bottle")
            page.locator("#category").select_option("Water Bottle")
            page.locator("#date").fill("2026-11-20")
            page.locator("#location").fill("Library, second floor")
            page.locator("#description").fill("Blue steel bottle with a sticker of a fox")
            page.locator("#contact").fill("student@example.edu")
            page.locator("button[type=submit]").click()
            expect(page.locator("#success-panel")).to_have_class("success-panel panel show")
            check("valid lost report shows success panel", True)
            page.screenshot(path=os.path.join(SHOTS, "lost_form_success.png"), full_page=True)
            _, stored = api("GET", "/api/items?type=Lost")
            check("lost report stored as Lost and Active",
                  stored["count"] == 1 and stored["items"][0]["status"] == "Active")

            # 5. Future date is rejected by the browser check (same wording as backend).
            page.goto(BASE + "/pages/report-found.html")
            expect(page.locator("#category option").nth(1)).to_have_text(meta["categories"][0])
            page.locator("#name").fill("Black umbrella")
            page.locator("#category").select_option("Bag")
            page.locator("#date").fill("2099-01-01")
            page.locator("#location").fill("Cafeteria")
            page.locator("#description").fill("Compact umbrella")
            page.locator("#contact").fill("office@example.edu")
            check("date input limits picking future dates",
                  page.locator("#date").get_attribute("max") == meta["today"])
            tashkent_today = datetime.datetime.now(ZoneInfo(DEMO_TZ)).date().isoformat()
            check("server date is the Asia/Tashkent date", meta["today"] == tashkent_today,
                  f"{meta['today']} vs {tashkent_today}")
            check("server reports the Asia/Tashkent offset", "+0500" in meta["timezone"], meta["timezone"])
            page.locator("button[type=submit]").click()
            expect(page.locator("#form-summary")).to_contain_text("Date cannot be in the future.")
            check("future date shows backend wording", True)

            # 6. Server validation details are shown, even when the browser check passes.
            #    LABELLED: the request body is rewritten in transit to an unknown category.
            def rewrite_category(route):
                if route.request.method == "POST":
                    body = json.loads(route.request.post_data)
                    body["category"] = "Gadgets"
                    route.continue_(post_data=json.dumps(body))
                else:
                    route.continue_()

            page.route("**/api/items", rewrite_category)
            page.locator("#date").fill("2026-11-20")
            page.locator("button[type=submit]").click()
            expect(page.locator("#form-summary")).to_contain_text("Category must be one of the listed categories.")
            expect(page.locator("[data-field=category] .error-text")).to_contain_text("Category must be")
            check("server 400 detail shown in summary and on the field", True)
            page.unroute("**/api/items")
            page.screenshot(path=os.path.join(SHOTS, "server_validation_error.png"), full_page=True)

            # 7. Found report saves, then "Report another" resets the form.
            page.locator("#category").select_option("Bag")
            page.locator("#date").fill("2026-11-20")
            page.locator("button[type=submit]").click()
            expect(page.locator("#success-panel")).to_have_class("success-panel panel show")
            page.locator("#report-again").click()
            expect(page.locator("form[data-report-type]")).to_be_visible()
            check("report another resets the found form", page.locator("#name").input_value() == "")

            # 8. Browse: search, filters, empty state, and item details.
            api("POST", "/api/items", {"name": "Student ID card", "category": "ID Card",
                                       "description": "Plastic card with a photo",
                                       "location": "Gym entrance", "date": "2026-11-18",
                                       "type": "Found", "contact": "gym@example.edu"})
            page.goto(BASE + "/pages/browse.html")
            expect(page.locator("#results-grid li")).to_have_count(3)
            check("browse lists all three reports", True)

            page.locator("#keyword").fill("bottle")
            expect(page.locator("#results-grid li")).to_have_count(1)
            check("keyword search narrows results", True)

            page.locator("#keyword").fill("")
            page.locator("label[for=type-found]").click()
            expect(page.locator("#results-grid li")).to_have_count(2)
            check("type filter Found returns two reports", True)

            page.locator("#category").select_option("ID Card")
            expect(page.locator("#results-grid li")).to_have_count(1)
            check("category filter narrows to one report", True)

            page.locator("#keyword").fill("nothing matches this")
            expect(page.locator("#results-state")).to_be_visible()
            check("no matches shows empty state", True)
            page.screenshot(path=os.path.join(SHOTS, "browse_empty.png"), full_page=True)

            page.locator("#clear-filters").click()
            expect(page.locator("#results-grid li")).to_have_count(3)
            check("clear filters restores all reports", True)

            # Cyrillic keyword search from the browse page: lower and upper case give the same result.
            api("POST", "/api/items", {"name": "Кошелёк чёрный", "category": "Wallet",
                                       "description": "Кожаный, с читательским билетом",
                                       "location": "Библиотека", "date": "2026-11-20",
                                       "type": "Lost", "contact": "student@example.edu"})
            page.locator("#keyword").fill("кошелёк")
            expect(page.locator("#results-grid li")).to_have_count(1)
            expect(page.locator("#results-grid")).to_contain_text("Кошелёк чёрный")
            check("Cyrillic keyword in lower case finds the report in the browse page", True)
            page.locator("#keyword").fill("КОШЕЛЁК")
            expect(page.locator("#results-grid")).to_contain_text("Кошелёк чёрный")
            expect(page.locator("#results-grid li")).to_have_count(1)
            check("Cyrillic keyword in capitals finds the same report in the browse page", True)
            page.locator("#clear-filters").click()
            expect(page.locator("#results-grid li")).to_have_count(4)
            check("clear filters restores all four reports after the Cyrillic check", True)

            page.locator("#keyword").fill("bottle")
            expect(page.locator("#results-grid li")).to_have_count(1)
            page.locator("#results-grid a.item-card").first.click()
            expect(page).to_have_url(BASE + "/pages/item.html?id=1")
            expect(page.locator("h1")).to_have_text("Blue water bottle")
            check("item details open from browse results", True)

            # 9. Status update persists across reload.
            page.locator("button[data-status=Returned]").click()
            expect(page.locator(".toast")).to_contain_text("Status changed to Returned.")
            page.reload()
            expect(page.locator("button[data-status=Returned]")).to_have_attribute("aria-pressed", "true")
            check("status change persists after reload", True)
            page.screenshot(path=os.path.join(SHOTS, "item_details.png"), full_page=True)

            # 10. Missing and invalid item IDs.
            page.goto(BASE + "/pages/item.html?id=999")
            expect(page.locator("h2").first).to_have_text("Report not found")
            check("unknown ID shows not-found panel", True)
            page.goto(BASE + "/pages/item.html?id=abc")
            expect(page.locator("h2").first).to_have_text("This report link is not valid")
            check("non-numeric ID shows invalid-link panel", True)

            # 11. A realistic set of reports for the screenshots (no filler records).
            seeds = [
                ("Black leather wallet", "Wallet", "Brown bifold, with a student card inside",
                 "Library, 2nd floor", "2026-11-18", "Lost", None),
                ("Silver laptop charger", "Electronics", "65 W USB-C charger with a white cable",
                 "Engineering Building, Room 310", "2026-11-19", "Lost", None),
                ("Grey hoodie, size M", "Clothing", "Small embroidered logo on the left sleeve",
                 "Gym changing rooms", "2026-11-17", "Lost", "Returned"),
                ("Physics lecture notes", "Books and Notes", "Spiral notebook, name written on the cover",
                 "Lecture Hall B", "2026-11-20", "Lost", None),
                ("Keys with a red fob", "Keys", "Three keys on a steel ring",
                 "Parking lot C", "2026-11-21", "Lost", None),
                ("Set of house keys", "Keys", "Two keys, one with a red tag",
                 "Cafeteria entrance", "2026-11-21", "Found", None),
                ("Navy backpack", "Bag", "Notebooks inside, front zip pocket open",
                 "Bus stop by the north gate", "2026-11-19", "Found", None),
                ("Wireless earbuds, one missing", "Electronics", "White case, left earbud not inside",
                 "Study area, 1st floor", "2026-11-22", "Found", None),
                ("Striped wool scarf", "Clothing", "Grey and mustard stripes",
                 "Library entrance", "2026-11-16", "Found", "Closed"),
                ("Casio scientific calculator", "Electronics", "Corner of the case is cracked",
                 "Exam hall 2", "2026-11-20", "Found", None),
                ("Green steel bottle", "Water Bottle", "Dent on one side, no label",
                 "Sports field", "2026-11-22", "Found", None),
                ("Reading glasses", "Other", "Black frames in a brown hard case",
                 "Café window seat", "2026-11-21", "Found", None),
            ]
            for name, category, description, location, date, kind, status in seeds:
                code, created = api("POST", "/api/items", {
                    "name": name, "category": category, "description": description,
                    "location": location, "date": date, "type": kind,
                    "contact": "campus.lost.found@example.edu"})
                assert code == 201, created
                if status:
                    code, _ = api("PUT", f"/api/items/{created['item']['id']}/status", {"status": status})
                    assert code == 200
            _, seeded = api("GET", "/api/items")
            check("realistic dataset is loaded for the screenshots", seeded["count"] >= 12,
                  f"count={seeded['count']}")

            # 12. Responsive layout: no horizontal overflow on phone and desktop widths.
            for width, height in [(375, 812), (1280, 900)]:
                page.set_viewport_size({"width": width, "height": height})
                for path, label in [("/", "home"), ("/pages/browse.html", "browse"),
                                    ("/pages/report-lost.html", "report-lost"),
                                    ("/pages/report-found.html", "report-found"),
                                    ("/pages/item.html?id=1", "item")]:
                    page.goto(BASE + path)
                    page.wait_for_load_state("networkidle")
                    check(f"no horizontal overflow: {label} at {width}px",
                          no_horizontal_overflow(page))
                    page.screenshot(path=os.path.join(SHOTS, f"{label}_{width}.png"), full_page=True)

            # 12b. Length limits: the form's maxlength and the backend count the same way, in
            #      UTF-16 code units (what the browser counts). Cyrillic letters count 1 each;
            #      emoji count 2 each.
            LIMITS = {"name": 80, "description": 500, "location": 120, "contact": 120}
            for path in ("/pages/report-lost.html", "/pages/report-found.html"):
                page.goto(BASE + path)
                for field, limit in LIMITS.items():
                    attr = page.locator(f"#{field}").get_attribute("maxlength")
                    check(f"{path.split('/')[-1]} {field} maxlength is {limit}",
                          attr == str(limit), f"got {attr}")

            page.goto(BASE + "/pages/report-lost.html")
            page.locator("#name").click()
            page.keyboard.type("ж" * 100)  # Cyrillic letters: the browser keeps 80
            check("browser keeps exactly 80 Cyrillic letters typed into name",
                  page.locator("#name").input_value() == "ж" * 80)
            page.locator("#name").fill("")
            page.locator("#name").click()
            page.keyboard.type("\U0001F600" * 50)  # emoji: 2 units each, so the browser keeps 40
            emoji_name = page.locator("#name").input_value()
            check("browser keeps 40 emoji (80 units) typed into name",
                  emoji_name == "\U0001F600" * 40, f"got {len(emoji_name)} characters")
            page.locator("#category").select_option("Wallet")
            page.locator("#date").fill("2026-11-20")
            page.locator("#location").fill("Library")
            page.locator("#description").fill("Leather bifold")
            page.locator("#contact").fill("student@example.edu")
            page.locator("button[type=submit]").click()
            expect(page.locator("#success-panel")).to_have_class("success-panel panel show")
            _, lost = api("GET", "/api/items?type=Lost")
            check("backend stores the exact emoji name the browser allowed",
                  any(item["name"] == "\U0001F600" * 40 for item in lost["items"]))

            # The same boundary from the backend: 80 units accepted, 81 refused.
            def lost_payload(name):
                return {"name": name, "category": "Wallet", "description": "Leather bifold",
                        "location": "Library", "date": "2026-11-20", "type": "Lost",
                        "contact": "student@example.edu"}
            code, _ = api("POST", "/api/items", lost_payload("ж" * 80))
            check("backend accepts an 80-letter Cyrillic name (the browser limit)", code == 201,
                  f"status {code}")
            code, body = api("POST", "/api/items", lost_payload("ж" * 81))
            check("backend refuses an 81-letter Cyrillic name with the 80 limit message",
                  code == 400 and "Name must be 80 characters or fewer." in json.dumps(body),
                  f"status {code}")

            # 13. Storage full (507): fill to the 100-record limit through the API.
            while True:
                _, health = api("GET", "/api/health")
                if health["records"] >= 100:
                    break
                api("POST", "/api/items", {"name": f"Filler {health['records']}", "category": "Other",
                                           "description": "Filler record", "location": "Hall",
                                           "date": "2026-11-01", "type": "Found",
                                           "contact": "filler@example.edu"})
            page.goto(BASE + "/pages/report-lost.html")
            expect(page.locator("#category option").nth(1)).to_have_text(meta["categories"][0])
            page.locator("#name").fill("Keys")
            page.locator("#category").select_option("Keys")
            page.locator("#date").fill("2026-11-20")
            page.locator("#location").fill("Hall")
            page.locator("#description").fill("Set of keys")
            page.locator("#contact").fill("keys@example.edu")
            page.locator("button[type=submit]").click()
            expect(page.locator("#form-summary")).to_contain_text("Storage is full")
            check("storage-full error is shown to the user", True)
            page.screenshot(path=os.path.join(SHOTS, "storage_full.png"), full_page=True)

            # 13. Network failure: stop the server, then reload the browse page.
            # The page is loaded while the server is up; then the server stops and a new
            # search runs, so the app's own fetch failure path shows the message.
            page.goto(BASE + "/pages/browse.html")
            expect(page.locator("#results-grid li").first).to_be_visible()
            stop_server(server)
            server = None
            page.locator("#keyword").fill("anything")
            expect(page.locator("#results-state")).to_contain_text("Cannot reach the Campus Lost", timeout=10000)
            check("network failure shows a readable message in the page", True)

            browser.close()
    finally:
        stop_server(server)
        shutil.rmtree(data_dir, ignore_errors=True)

    check("no JavaScript errors in the console", not js_errors, "; ".join(js_errors[:5]))
    print(f"\nBrowser checks passed: {passed}")
    print(f"Browser checks failed: {len(failed)}")
    if failed:
        print("Failed: " + ", ".join(failed))
    return 0 if not failed else 1


if __name__ == "__main__":
    sys.exit(main())
