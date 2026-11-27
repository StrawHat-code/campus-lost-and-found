// static_files.cpp
// See static_files.h for the rules this file implements.

#include "static_files.h"

#include <algorithm>
#include <cctype>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace {

// Splits a URL path into segments, skipping empty ones ("//" is treated as "/").
// Returns false if the path contains a "." or ".." segment, a backslash, or a NUL byte.
bool splitSegments(const std::string& urlPath, std::vector<std::string>& segments) {
    if (urlPath.empty() || urlPath[0] != '/') {
        return false;
    }
    if (urlPath.find('\\') != std::string::npos || urlPath.find('\0') != std::string::npos) {
        return false;
    }
    std::string current;
    for (std::size_t i = 1; i <= urlPath.size(); ++i) {
        char c = (i < urlPath.size()) ? urlPath[i] : '/';
        if (c != '/') {
            current.push_back(c);
            continue;
        }
        if (!current.empty()) {
            if (current == "." || current == "..") {
                return false;
            }
            segments.push_back(current);
            current.clear();
        }
    }
    return true;
}

}  // namespace

std::vector<std::string> findSymlinks(const fs::path& root) {
    std::vector<std::string> links;
    std::error_code ec;
    // The default options do not follow symbolic links, so links are reported and not entered.
    for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code linkEc;
        if (it->is_symlink(linkEc)) {
            // lexically_relative compares the paths as written. fs::relative would resolve the
            // link to its target first and report the wrong name.
            links.push_back(it->path().lexically_relative(root).generic_string());
        }
    }
    std::sort(links.begin(), links.end());
    return links;
}

bool resolveStaticPath(const fs::path& root, const std::string& urlPath, fs::path& file) {
    std::vector<std::string> segments;
    if (!splitSegments(urlPath, segments)) {
        return false;
    }
    if (segments.empty()) {
        segments.push_back("index.html");
    }

    fs::path current = root;
    for (const std::string& segment : segments) {
        current /= segment;
        std::error_code ec;
        fs::file_status status = fs::symlink_status(current, ec);
        if (ec || fs::is_symlink(status) || !fs::exists(status)) {
            return false;
        }
    }

    std::error_code ec;
    if (!fs::is_regular_file(current, ec) || ec) {
        return false;
    }

    // Final containment check: the canonical file must still lie inside the canonical root.
    fs::path canonicalRoot = fs::weakly_canonical(root, ec);
    if (ec) {
        return false;
    }
    fs::path canonicalFile = fs::weakly_canonical(current, ec);
    if (ec) {
        return false;
    }
    auto mismatch = std::mismatch(canonicalRoot.begin(), canonicalRoot.end(),
                                  canonicalFile.begin(), canonicalFile.end());
    if (mismatch.first != canonicalRoot.end()) {
        return false;
    }

    file = current;
    return true;
}

std::string contentTypeFor(const fs::path& file) {
    std::string ext = file.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".js") return "text/javascript; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".txt") return "text/plain; charset=utf-8";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".woff2") return "font/woff2";
    return "application/octet-stream";
}
