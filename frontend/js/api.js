// api.js
// The only file that talks to the C++ backend. Pages call these functions and
// never build request URLs themselves. Every failure is turned into an
// ApiError, so the UI can show the backend's messages and detail lines.

export class ApiError extends Error {
  // kind is "network" (server unreachable), "http" (the backend answered with an error),
  // or "invalid" (the request could not be sent).
  constructor(kind, status, message, details = []) {
    super(message);
    this.name = "ApiError";
    this.kind = kind;
    this.status = status;
    this.details = details;
  }
}

async function request(method, path, body) {
  const options = { method, headers: { Accept: "application/json" } };
  if (body !== undefined) {
    options.headers["Content-Type"] = "application/json";
    options.body = JSON.stringify(body);
  }

  let response;
  try {
    response = await fetch(path, options);
  } catch (error) {
    throw new ApiError(
      "network",
      0,
      "Cannot reach the Campus Lost & Found server. Check that it is still running, then try again."
    );
  }

  let data = {};
  try {
    data = await response.json();
  } catch (error) {
    data = {};
  }

  if (!response.ok) {
    const message = data.error || `The server returned an unexpected error (HTTP ${response.status}).`;
    throw new ApiError("http", response.status, message, Array.isArray(data.details) ? data.details : []);
  }
  return data;
}

// Builds a query string from only the filters that have a value.
function buildQuery(params) {
  const search = new URLSearchParams();
  for (const [key, value] of Object.entries(params)) {
    if (value !== undefined && value !== null && String(value).trim() !== "") {
      search.set(key, String(value).trim());
    }
  }
  const text = search.toString();
  return text ? `?${text}` : "";
}

export const api = {
  // Categories, types, statuses, and the server's date and time zone.
  meta: () => request("GET", "/api/meta"),

  // Records, newest last. Optional filters: keyword, category, type, status.
  listItems: (filters = {}) => request("GET", `/api/items${buildQuery(filters)}`),

  // One record. Throws an ApiError with status 404 if it does not exist.
  getItem: (id) => request("GET", `/api/items/${encodeURIComponent(id)}`),

  // Creates a lost or found report. The backend validates everything.
  createItem: (report) => request("POST", "/api/items", report),

  // Changes the status of one record.
  updateStatus: (id, status) =>
    request("PUT", `/api/items/${encodeURIComponent(id)}/status`, { status }),
};
