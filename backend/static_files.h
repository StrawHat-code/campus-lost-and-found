// static_files.h
// Safe mapping from a website URL path to a file inside the frontend folder.
//
// Rules (see static_files.cpp for details):
//   - The URL path is already percent-decoded by the HTTP library.
//   - Any "." or ".." segment, backslash, or NUL byte is refused.
//   - Every segment below the frontend folder must be a real file or folder, not a symbolic link.
//   - The final file must be a regular file inside the frontend folder.
//   - The frontend folder itself may be reached through a symlinked parent path (for example
//     /tmp on macOS), because only the parts below it are checked.

#pragma once

#include <filesystem>
#include <string>
#include <vector>

// Returns the relative paths of all symbolic links below root. Does not follow links.
// An empty result means the folder contains no symbolic links.
std::vector<std::string> findSymlinks(const std::filesystem::path& root);

// Maps a decoded URL path such as "/css/style.css" to a file under root.
// "/" maps to root/index.html. Returns false for anything that is not a regular file
// inside root, including folders, missing files, and any path through a symbolic link.
bool resolveStaticPath(const std::filesystem::path& root, const std::string& urlPath,
                       std::filesystem::path& file);

// Content-Type header value for a file, chosen from its extension.
std::string contentTypeFor(const std::filesystem::path& file);
