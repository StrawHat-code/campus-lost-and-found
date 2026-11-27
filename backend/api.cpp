// api.cpp
// Route handlers for the HTTP API. Each handler:
//   1. reads and checks the request,
//   2. calls ItemStore (under the mutex),
//   3. returns JSON with an appropriate HTTP status code.

#include "api.h"

#include <exception>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "static_files.h"

#include "Item.h"
#include "nlohmann/json.hpp"
#include "validation.h"

using json = nlohmann::json;

namespace {

// Sends a JSON body with the given status code.
void sendJson(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json");
}

// Sends an error body: {"error": "...", "details": [...]}.
void sendError(httplib::Response& res, int status, const std::string& message,
               const std::vector<std::string>& details = {}) {
    sendJson(res, status, json{{"error", message}, {"details", details}});
}

// Converts an Item to a JSON object with the same field names as the PRD.
json itemToJson(const Item& item) {
    return json{{"id", item.id},
                {"name", item.name},
                {"category", item.category},
                {"description", item.description},
                {"location", item.location},
                {"date", item.date},
                {"type", item.type},
                {"status", item.status},
                {"contact", item.contact}};
}

// Reads one text field from a JSON object.
// Missing fields become "". Fields that are not strings are reported in problems.
// Text is trimmed of surrounding whitespace.
void readTextField(const json& body, const std::string& key, std::string& out,
                   std::vector<std::string>& problems) {
    out.clear();
    if (!body.contains(key) || body[key].is_null()) {
        return;
    }
    if (!body[key].is_string()) {
        problems.push_back(key + " must be text.");
        return;
    }
    out = trimText(body[key].get<std::string>());
}

// Builds an Item from a JSON request body. The client's "status" is ignored:
// every new report starts as Active.
bool itemFromJson(const json& body, Item& item, std::vector<std::string>& problems) {
    if (!body.is_object()) {
        problems.push_back("Request body must be a JSON object.");
        return false;
    }

    readTextField(body, "name", item.name, problems);
    readTextField(body, "category", item.category, problems);
    readTextField(body, "description", item.description, problems);
    readTextField(body, "location", item.location, problems);
    readTextField(body, "date", item.date, problems);
    readTextField(body, "type", item.type, problems);
    readTextField(body, "contact", item.contact, problems);

    item.status = STATUS_ACTIVE;
    return problems.empty();
}

// Parses an ID from the URL. Only digits are accepted.
// Returns false for text such as "abc" or "-1".
bool parseIdParam(const std::string& text, int& id) {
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

// Maps a storage result to an HTTP error response.
// Returns true if the caller should stop (an error was sent).
bool sendStoreError(httplib::Response& res, StoreStatus status,
                    const std::vector<std::string>& problems) {
    switch (status) {
        case StoreStatus::Ok:
            return false;
        case StoreStatus::InvalidInput:
            sendError(res, 400, "The report is not valid.", problems);
            return true;
        case StoreStatus::Full:
            sendError(res, 507, "Storage is full.", problems);
            return true;
        case StoreStatus::NotFound:
            sendError(res, 404, "Record not found.", problems);
            return true;
        case StoreStatus::SaveFailed:
            sendError(res, 500, "The record could not be saved to disk.", problems);
            return true;
        case StoreStatus::NotLoaded:
            sendError(res, 500, "Storage is not available.", problems);
            return true;
    }
    return true;
}

}  // namespace

namespace {

// The methods an API address accepts, as an Allow header value. Empty if no API route has that address.
std::string allowedMethodsForApi(const std::string& path) {
    if (path == "/api/health" || path == "/api/meta") {
        return "GET, HEAD";
    }
    if (path == "/api/items") {
        return "GET, HEAD, POST";
    }
    const std::string itemPrefix = "/api/items/";
    if (path.rfind(itemPrefix, 0) == 0) {
        std::string rest = path.substr(itemPrefix.size());
        std::size_t slash = rest.find('/');
        if (rest.empty()) {
            return "";
        }
        if (slash == std::string::npos) {
            return "GET, HEAD";
        }
        if (rest.substr(slash) == "/status") {
            return "PUT";
        }
    }
    return "";
}

// Chooses the response for a request that no route handled:
//   - an API address that exists with other methods: 405 with an Allow header,
//   - any other unknown API address: JSON 404,
//   - a website file that exists but was requested with another method: 405 with Allow: GET, HEAD,
//   - any other website path: plain-text 404.
void sendRoutingError(const httplib::Request& req, httplib::Response& res,
                      const std::filesystem::path& frontendRoot) {
    if (req.path.rfind("/api/", 0) == 0) {
        std::string allow = allowedMethodsForApi(req.path);
        if (!allow.empty()) {
            res.set_header("Allow", allow);
            sendError(res, 405, "This address does not accept that method.");
        } else {
            sendError(res, 404, "No such API route.");
        }
        return;
    }
    std::filesystem::path file;
    if (resolveStaticPath(frontendRoot, req.path, file)) {
        res.set_header("Allow", "GET, HEAD");
        res.status = 405;
        res.set_content("Method not allowed for this file.", "text/plain; charset=utf-8");
        return;
    }
    res.status = 404;
    res.set_content("Page not found.", "text/plain; charset=utf-8");
}

}  // namespace

void registerRoutes(httplib::Server& server, ItemStore& store, std::mutex& storeMutex,
                    const std::filesystem::path& frontendRoot) {
    // Health check. Also reports how many malformed lines were skipped on load.
    server.Get("/api/health", [&store, &storeMutex](const httplib::Request&,
                                                    httplib::Response& res) {
        std::lock_guard<std::mutex> lock(storeMutex);
        sendJson(res, 200, json{{"status", "ok"},
                                {"records", store.count()},
                                {"skippedLines", store.skippedLineCount()}});
    });

    // List records, with optional filters.
    server.Get("/api/items", [&store, &storeMutex](const httplib::Request& req,
                                                   httplib::Response& res) {
        std::string keyword = trimText(req.get_param_value("keyword"));
        std::string category = trimText(req.get_param_value("category"));
        std::string type = trimText(req.get_param_value("type"));
        std::string status = trimText(req.get_param_value("status"));

        // Unknown filter values are reported instead of silently returning nothing.
        std::vector<std::string> problems;
        if (!category.empty() && !isValidCategory(category)) {
            problems.push_back("Unknown category: " + category);
        }
        if (!type.empty() && !isValidType(type)) {
            problems.push_back("Type filter must be Lost or Found.");
        }
        if (!status.empty() && !isValidStatus(status)) {
            problems.push_back("Status filter must be Active, Returned, or Closed.");
        }
        if (!problems.empty()) {
            sendError(res, 400, "Invalid search filter.", problems);
            return;
        }

        std::vector<Item> found;
        {
            std::lock_guard<std::mutex> lock(storeMutex);
            found = store.search(keyword, category, type, status);
        }

        json items = json::array();
        for (const Item& item : found) {
            items.push_back(itemToJson(item));
        }
        sendJson(res, 200, json{{"count", items.size()}, {"items", items}});
    });

    // Get one record by ID.
    server.Get(R"(/api/items/([^/]+))", [&store, &storeMutex](const httplib::Request& req,
                                                             httplib::Response& res) {
        int id = 0;
        if (!parseIdParam(req.matches[1], id)) {
            sendError(res, 400, "The ID must be a positive whole number.");
            return;
        }

        Item item;
        bool found;
        {
            std::lock_guard<std::mutex> lock(storeMutex);
            found = store.findById(id, item);
        }
        if (!found) {
            sendError(res, 404, "No record exists with ID " + std::to_string(id) + ".");
            return;
        }
        sendJson(res, 200, json{{"item", itemToJson(item)}});
    });

    // Create a lost or found report.
    server.Post("/api/items", [&store, &storeMutex](const httplib::Request& req,
                                                    httplib::Response& res) {
        json body;
        try {
            body = json::parse(req.body);
        } catch (const json::parse_error&) {
            sendError(res, 400, "The request body must be valid JSON.");
            return;
        }

        Item item;
        std::vector<std::string> problems;
        if (!itemFromJson(body, item, problems)) {
            sendError(res, 400, "The report is not valid.", problems);
            return;
        }

        StoreStatus status;
        {
            std::lock_guard<std::mutex> lock(storeMutex);
            status = store.add(item, todayIsoDate(), problems);
        }
        if (sendStoreError(res, status, problems)) {
            return;
        }
        sendJson(res, 201, json{{"message", "Report created."}, {"item", itemToJson(item)}});
    });

    // Change the status of a record.
    server.Put(R"(/api/items/([^/]+)/status)", [&store, &storeMutex](const httplib::Request& req,
                                                                    httplib::Response& res) {
        int id = 0;
        if (!parseIdParam(req.matches[1], id)) {
            sendError(res, 400, "The ID must be a positive whole number.");
            return;
        }

        json body;
        try {
            body = json::parse(req.body);
        } catch (const json::parse_error&) {
            sendError(res, 400, "The request body must be valid JSON.");
            return;
        }

        std::vector<std::string> problems;
        std::string newStatus;
        if (!body.is_object()) {
            sendError(res, 400, "The request body must be a JSON object.");
            return;
        }
        readTextField(body, "status", newStatus, problems);
        if (!problems.empty()) {
            sendError(res, 400, "The status is not valid.", problems);
            return;
        }

        // Update and re-read under one lock, so the response shows the state this request produced.
        std::string message;
        StoreStatus result;
        Item updated;
        {
            std::lock_guard<std::mutex> lock(storeMutex);
            result = store.updateStatus(id, newStatus, message);
            if (result == StoreStatus::Ok) {
                store.findById(id, updated);
            }
        }
        if (result != StoreStatus::Ok) {
            // updateStatus fills message, so pass it through as the detail.
            sendStoreError(res, result, {message});
            return;
        }
        sendJson(res, 200, json{{"message", "Status updated."}, {"item", itemToJson(updated)}});
    });

    // Shared settings for the frontend. The dropdowns are filled from these
    // lists, so the frontend and the backend validation always use the same values.
    server.Get("/api/meta", [](const httplib::Request&, httplib::Response& res) {
        json categories = json::array();
        for (const std::string& category : ALLOWED_CATEGORIES) {
            categories.push_back(category);
        }
        sendJson(res, 200, json{{"categories", categories},
                                {"types", json::array({TYPE_LOST, TYPE_FOUND})},
                                {"statuses", json::array({STATUS_ACTIVE, STATUS_RETURNED, STATUS_CLOSED})},
                                {"today", todayIsoDate()},
                                {"timezone", serverTimeZoneDescription()}});
    });

    // Website files. Registered after the API routes, so it only sees requests that no
    // API route matched. Every file goes through resolveStaticPath, which refuses
    // "..", backslashes, folders, and any path that passes through a symbolic link.
    server.Get(".*", [frontendRoot](const httplib::Request& req, httplib::Response& res) {
        std::filesystem::path file;
        if (req.path.rfind("/api/", 0) == 0 || !resolveStaticPath(frontendRoot, req.path, file)) {
            sendRoutingError(req, res, frontendRoot);
            return;
        }
        std::ifstream in(file, std::ios::binary);
        if (!in) {
            sendRoutingError(req, res, frontendRoot);
            return;
        }
        std::ostringstream content;
        content << in.rdbuf();
        res.set_content(content.str(), contentTypeFor(file));
    });

    // Anything no route handled (unsupported method, unknown address). Only fill in
    // the body when a route has not already set one, so a specific 404 such as
    // "No record exists with ID 999" is kept.
    server.set_error_handler([frontendRoot](const httplib::Request& req, httplib::Response& res) {
        if (res.status == 404 && res.body.empty()) {
            sendRoutingError(req, res, frontendRoot);
        }
    });

    // Any unexpected failure becomes a JSON 500 instead of crashing the server.
    server.set_exception_handler([](const httplib::Request&, httplib::Response& res,
                                    std::exception_ptr) {
        sendError(res, 500, "Unexpected server error.");
    });
}
