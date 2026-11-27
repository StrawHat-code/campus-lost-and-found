// browse.js
// Browse and search page. Every result comes from GET /api/items, so the
// filters are applied by the C++ backend. The filters are stored in the URL,
// so a search can be bookmarked or shared.

import { api } from "./api.js";
import { loadMeta, fillSelect, itemCard, describeError, escapeHtml } from "./app.js";

const els = {
  keyword: document.getElementById("keyword"),
  category: document.getElementById("category"),
  status: document.getElementById("status"),
  typeInputs: [...document.querySelectorAll('input[name="type"]')],
  clear: document.getElementById("clear-filters"),
  count: document.getElementById("results-count"),
  grid: document.getElementById("results-grid"),
  state: document.getElementById("results-state"),
  form: document.getElementById("search-form"),
};

// Only the newest request may update the page. This stops a slow response
// from an earlier search from overwriting a later one.
let latestRequest = 0;
let debounceTimer = null;

function readFilters() {
  const checked = els.typeInputs.find((input) => input.checked);
  return {
    keyword: els.keyword.value.trim(),
    category: els.category.value,
    type: checked ? checked.value : "",
    status: els.status.value,
  };
}

function writeFilters(filters) {
  els.keyword.value = filters.keyword;
  els.category.value = filters.category;
  els.status.value = filters.status;
  for (const input of els.typeInputs) {
    input.checked = input.value === filters.type;
  }
}

function filtersFromUrl() {
  const params = new URLSearchParams(window.location.search);
  return {
    keyword: params.get("keyword") || "",
    category: params.get("category") || "",
    type: params.get("type") || "",
    status: params.get("status") || "",
  };
}

function updateUrl(filters) {
  const params = new URLSearchParams();
  for (const [key, value] of Object.entries(filters)) {
    if (value) {
      params.set(key, value);
    }
  }
  const query = params.toString();
  window.history.replaceState(null, "", query ? `?${query}` : window.location.pathname);
}

function hasActiveFilters(filters) {
  return Object.values(filters).some((value) => value !== "");
}

function setLoading() {
  els.count.innerHTML = '<span class="loading">Searching the reports…</span>';
  els.grid.innerHTML = "";
  els.state.hidden = true;
}

function renderResults(items, filters) {
  const total = items.length;
  els.count.textContent = `${total} item${total === 1 ? "" : "s"} found`;

  if (total === 0) {
    els.grid.innerHTML = "";
    els.state.hidden = false;
    const filtered = hasActiveFilters(filters);
    els.state.innerHTML = `
      <svg viewBox="0 0 160 120" aria-hidden="true" focusable="false">
        <ellipse cx="80" cy="104" rx="56" ry="8" fill="#D6D6D6"/>
        <circle cx="80" cy="54" r="38" fill="#F2C4CE"/>
        <circle cx="72" cy="50" r="20" fill="#FFFFFF" stroke="#2C2B30" stroke-width="3"/>
        <path d="M86 64l18 18" stroke="#2C2B30" stroke-width="5" stroke-linecap="round"/>
        <path d="M128 18l3 7 7 3-7 3-3 7-3-7-7-3 7-3z" fill="#F58F7C"/>
      </svg>
      <h3>${filtered ? "No items match these filters" : "Nothing has been reported yet"}</h3>
      <p>${filtered
        ? "Try a shorter search, or clear the filters to see every report."
        : "When someone reports a lost or found item, it will appear here."}</p>
      <div class="actions">
        ${filtered ? '<button type="button" class="btn btn-secondary" data-clear-empty>Clear filters</button>' : ""}
        <a class="btn btn-primary" href="/pages/report-lost.html">Report a lost item</a>
      </div>`;
    const clearButton = els.state.querySelector("[data-clear-empty]");
    if (clearButton) {
      clearButton.addEventListener("click", clearFilters);
    }
    return;
  }

  els.grid.innerHTML = items.map(itemCard).join("");
}

function renderError(error) {
  els.count.textContent = "";
  els.grid.innerHTML = "";
  els.state.hidden = false;
  els.state.innerHTML = `
    <h3>We couldn't load the reports</h3>
    <p role="alert">${escapeHtml(describeError(error))}</p>
    <div class="actions"><button type="button" class="btn btn-primary" data-retry>Try again</button></div>`;
  els.state.querySelector("[data-retry]").addEventListener("click", search);
}

async function search() {
  const requestId = ++latestRequest;
  const filters = readFilters();
  updateUrl(filters);
  setLoading();

  try {
    const data = await api.listItems(filters);
    if (requestId === latestRequest) {
      renderResults(data.items, filters);
    }
  } catch (error) {
    if (requestId === latestRequest) {
      renderError(error);
    }
  }
}

function clearFilters() {
  writeFilters({ keyword: "", category: "", type: "", status: "" });
  search();
}

// Typing in the search box waits 250 ms after the last key, so the page
// does not send a request for every letter.
els.keyword.addEventListener("input", () => {
  clearTimeout(debounceTimer);
  debounceTimer = setTimeout(search, 250);
});
els.form.addEventListener("submit", (event) => {
  event.preventDefault();
  clearTimeout(debounceTimer);
  search();
});
els.category.addEventListener("change", search);
els.status.addEventListener("change", search);
for (const input of els.typeInputs) {
  input.addEventListener("change", search);
}
els.clear.addEventListener("click", clearFilters);

async function init() {
  const initial = filtersFromUrl();
  try {
    const meta = await loadMeta();
    fillSelect(els.category, meta.categories, { placeholder: "All categories" });
    fillSelect(els.status, meta.statuses, { placeholder: "Any status" });
    // Values in the URL that the backend does not know are ignored.
    if (!meta.categories.includes(initial.category)) initial.category = "";
    if (!meta.statuses.includes(initial.status)) initial.status = "";
    if (!["Lost", "Found"].includes(initial.type)) initial.type = "";
    writeFilters(initial);
    await search();
  } catch (error) {
    renderError(error);
  }
}

init();
