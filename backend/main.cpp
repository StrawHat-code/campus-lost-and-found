// main.cpp
// Starts the Campus Lost & Found C++ backend.
//
// Usage:
//   campus_lost_found_server [port] [data-file] [frontend-dir]
//
// Defaults: port 8080, data file data/items.csv, frontend folder frontend/.
// Run from the project root so the default relative paths resolve.
//
// The same server process serves the website (frontend-dir at "/") and the
// API (under "/api/"), so no CORS setup is needed.
// The server listens only on 127.0.0.1 (this computer). The PRD has no user
// accounts or authentication, so the API is not exposed to the network.

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

#include "api.h"
#include "httplib.h"
#include "static_files.h"
#include "storage.h"
#include "validation.h"

namespace {

const int DEFAULT_PORT = 8080;
const char* const DEFAULT_DATA_FILE = "data/items.csv";
const char* const DEFAULT_FRONTEND_DIR = "frontend";

// Converts text to a port number. Returns false unless it is between 1 and 65535.
bool parsePort(const std::string& text, int& port) {
    if (text.empty() || text.size() > 5) {
        return false;
    }
    int value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10 + (c - '0');
    }
    if (value < 1 || value > 65535) {
        return false;
    }
    port = value;
    return true;
}

}  // namespace

int main(int argc, char* argv[]) {
    int port = DEFAULT_PORT;

    // Use the port assigned by the hosting platform, if available.
    const char* environmentPort = std::getenv("PORT");

    if (environmentPort != nullptr && environmentPort[0] != '\0') {
        if (!parsePort(environmentPort, port)) {
            std::cerr << "Invalid PORT environment variable.\n";
            return EXIT_FAILURE;
        }
    }
    std::string dataFile = DEFAULT_DATA_FILE;
    std::string frontendDir = DEFAULT_FRONTEND_DIR;

    if (argc >= 2 && !parsePort(argv[1], port)) {
        std::cerr << "Invalid port: " << argv[1] << " (use a number from 1 to 65535)\n";
        return EXIT_FAILURE;
    }
    if (argc >= 3) {
        dataFile = argv[2];
    }
    if (argc >= 4) {
        frontendDir = argv[3];
    }

    // Refuse to start without the website files, so a wrong working
    // directory is reported immediately instead of showing 404 pages.
    if (!std::filesystem::exists(std::filesystem::path(frontendDir) / "index.html")) {
        std::cerr << "Startup failed: frontend not found. Expected " << frontendDir
                  << "/index.html. Run the server from the project root, or pass the "
                  << "frontend folder as the third argument.\n";
        return EXIT_FAILURE;
    }

    // Load existing records before accepting any request. If the file is
    // unusable, stop now instead of running without data.
    ItemStore store(dataFile);
    std::string error;
    if (!store.load(error)) {
        std::cerr << "Startup failed: " << error << "\n";
        return EXIT_FAILURE;
    }

    std::cout << "Loaded " << store.count() << " record(s) from " << dataFile << "\n";
    if (store.skippedLineCount() > 0) {
        std::cerr << "Warning: skipped " << store.skippedLineCount()
                  << " malformed line(s). They were kept in the file unchanged.\n";
    }

    // Symbolic links are not allowed inside the frontend folder. Refuse to start if any
    // exist, so a link cannot make files outside the folder reachable. Links created
    // after startup are refused per request (see static_files.cpp).
    std::vector<std::string> symlinks = findSymlinks(frontendDir);
    if (!symlinks.empty()) {
        std::cerr << "Startup failed: the frontend folder contains symbolic links, which are not allowed:\n";
        for (const std::string& link : symlinks) {
            std::cerr << "  " << link << "\n";
        }
        std::cerr << "Remove the links, or copy the files instead, then start the server again.\n";
        return EXIT_FAILURE;
    }

    // Website files and the API share one server. Routes under /api/ are registered
    // first; website files are served from the frontend folder for any other path.
    httplib::Server server;
    std::mutex storeMutex;
    registerRoutes(server, store, storeMutex, frontendDir);

    // Report the date the server uses for "today" so the demo operator can
    // confirm the time zone. Future-date checks use this date.
    // TZ is the environment variable that selects the time zone. Showing it
    // makes clear whether the configured zone (for example Asia/Tashkent) is in use,
    // or the computer's own default.
    const char* tzSetting = std::getenv("TZ");
    std::cout << "TZ setting: " << (tzSetting ? tzSetting : "not set (using this computer's default)")
              << "\n";
    std::cout << "Server date for future-date checks: " << todayIsoDate()
              << " (time zone: " << serverTimeZoneDescription() << ")\n";
    std::cout << "Campus Lost & Found running at http://127.0.0.1:" << port
              << "  (website and API; press Ctrl+C to stop)" << std::endl;

    if (!server.listen("0.0.0.0", port)) {
        std::cerr << "Could not listen on port " << port
                  << ". Is another program using it?\n";
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
