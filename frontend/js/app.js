// app.js
// Shared helpers for every page: escaping, dates, badges, icons, toasts, and
// the cached server settings (categories, statuses, server date).

import { api } from "./api.js";

// Escapes text before it is placed into HTML. All server data goes through this.
export function escapeHtml(value) {
  return String(value ?? "")
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;")
    .replaceAll("'", "&#39;");
}

// Formats YYYY-MM-DD as "22 Nov 2026". The date is handled in UTC, so the
// browser's time zone cannot shift it to the previous day.
export function formatDate(isoDate) {
  const date = new Date(`${isoDate}T00:00:00Z`);
  if (Number.isNaN(date.getTime())) {
    return isoDate;
  }
  return new Intl.DateTimeFormat("en-GB", {
    day: "numeric",
    month: "short",
    year: "numeric",
    timeZone: "UTC",
  }).format(date);
}

export function typeBadge(type) {
  const css = type === "Lost" ? "badge-lost" : "badge-found";
  return `<span class="badge ${css}">${escapeHtml(type)}</span>`;
}

const STATUS_CLASSES = {
  Active: "badge-status-active",
  Returned: "badge-status-returned",
  Closed: "badge-status-closed",
};

export function statusBadge(status) {
  const css = STATUS_CLASSES[status] || "badge-status-closed";
  return `<span class="badge ${css}">${escapeHtml(status)}</span>`;
}

// Simple line icons (stroke-based, 24 by 24 grid). Used for categories and empty states.
const ICON_PATHS = {
  Electronics: '<rect x="7" y="2" width="10" height="20" rx="2"/><path d="M11 18h2"/>',
  Keys: '<circle cx="8" cy="15" r="4"/><path d="M11 12l9-9M17 6l3 3M14 9l2 2"/>',
  Wallet: '<rect x="3" y="6" width="18" height="13" rx="3"/><path d="M16 12.5h2M3 9h18"/>',
  Bag: '<path d="M5 8h14l-1 12H6L5 8z"/><path d="M9 8V6a3 3 0 0 1 6 0v2"/>',
  Clothing: '<path d="M9 3l-5 3 2 4 2-1v11h8V9l2 1 2-4-5-3a3 3 0 0 1-6 0z"/>',
  "Books and Notes": '<path d="M4 5a2 2 0 0 1 2-2h12v16H6a2 2 0 0 0-2 2z"/><path d="M4 19V5"/>',
  "ID Card": '<rect x="3" y="5" width="18" height="14" rx="2"/><circle cx="9" cy="11" r="2"/><path d="M14 10h4M14 14h3"/>',
  "Water Bottle": '<path d="M9 2h6v3l1 2v13a2 2 0 0 1-2 2h-4a2 2 0 0 1-2-2V7l1-2z"/>',
  Other: '<circle cx="12" cy="12" r="9"/><path d="M9.5 9.5a2.5 2.5 0 1 1 3.5 2.3c-.6.3-1 .9-1 1.6V14M12 17.5h.01"/>',
};

export function categoryIcon(category) {
  const paths = ICON_PATHS[category] || ICON_PATHS.Other;
  return `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true" focusable="false">${paths}</svg>`;
}

// Shows a short message at the bottom of the page. kind is "success", "error", or "info".
let toastTimer = null;
export function showToast(message, kind = "info") {
  const toast = document.getElementById("toast");
  if (!toast) {
    return;
  }
  toast.textContent = message;
  toast.className = `toast ${kind}`;
  toast.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => {
    toast.hidden = true;
  }, 4200);
}

// Loads the server settings once per page. Other calls reuse the same result.
let metaPromise = null;
export function loadMeta() {
  if (!metaPromise) {
    metaPromise = api.meta().catch((error) => {
      metaPromise = null; // allow a retry on the next call
      throw error;
    });
  }
  return metaPromise;
}

// Fills a <select> with options. Keeps the first option as a placeholder when given.
export function fillSelect(select, values, { placeholder = null, selected = "" } = {}) {
  const options = [];
  if (placeholder !== null) {
    options.push(`<option value="">${escapeHtml(placeholder)}</option>`);
  }
  for (const value of values) {
    const isSelected = value === selected ? " selected" : "";
    options.push(`<option value="${escapeHtml(value)}"${isSelected}>${escapeHtml(value)}</option>`);
  }
  select.innerHTML = options.join("");
}

// One report as a clickable card. Used on the home page and the browse page.
export function itemCard(item) {
  return `
    <li>
      <a class="item-card" href="/pages/item.html?id=${encodeURIComponent(item.id)}">
        <div class="badges">${typeBadge(item.type)}${statusBadge(item.status)}</div>
        <h3>${escapeHtml(item.name)}</h3>
        <p class="meta">${categoryIcon(item.category)}<span>${escapeHtml(item.category)} · ${escapeHtml(item.location)}</span></p>
        <p class="preview">${escapeHtml(item.description)}</p>
        <p class="foot">Reported ${escapeHtml(formatDate(item.date))} · #${escapeHtml(item.id)}</p>
      </a>
    </li>`;
}

// Returns a readable message for any error from api.js.
export function describeError(error) {
  if (error && error.kind === "network") {
    return error.message;
  }
  if (error && error.message) {
    return error.message;
  }
  return "Something went wrong. Please try again.";
}
