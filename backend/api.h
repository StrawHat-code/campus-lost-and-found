// api.h
// HTTP API that the frontend calls. All business logic stays in the C++
// backend. The routes only translate between HTTP/JSON and ItemStore.

#ifndef CAMPUS_LOST_FOUND_API_H
#define CAMPUS_LOST_FOUND_API_H

#include <filesystem>
#include <mutex>

#include "httplib.h"
#include "storage.h"

// Registers every route on the server.
//
// store and storeMutex must outlive the server. cpp-httplib handles requests
// on several threads, so every route locks storeMutex before it touches the
// store.
//
// Routes:
//   GET    /api/health
//   GET    /api/items                 (query: keyword, category, type, status)
//   GET    /api/items/{id}
//   POST   /api/items                 (JSON body)
//   PUT    /api/items/{id}/status     (JSON body: {"status": "..."})
//
// Website files: GET and HEAD requests for any other path are served from frontendRoot
// (see static_files.h for the safety rules). Requests with an unsupported method get
// 405 Method Not Allowed with an Allow header listing the supported methods.
void registerRoutes(httplib::Server& server, ItemStore& store, std::mutex& storeMutex,
                    const std::filesystem::path& frontendRoot);

#endif  // CAMPUS_LOST_FOUND_API_H
