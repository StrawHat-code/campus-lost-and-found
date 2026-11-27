// item.js
// Item details page. Reads ?id= from the address, loads that record from
// GET /api/items/{id}, and lets the user change its status with PUT.

import { api, ApiError } from "./api.js";
import {
  loadMeta,
  formatDate,
  typeBadge,
  statusBadge,
  categoryIcon,
  escapeHtml,
  showToast,
  describeError,
} from "./app.js";

const main = document.getElementById("item-main");

// Short plain-English explanation shown under the status buttons.
const STATUS_HELP = {
  Active: "The item is still waiting to be claimed.",
  Returned: "The item has been handed back to its owner.",
  Closed: "No further action is needed on this report.",
};

const ID_PATTERN = /^[0-9]+$/;

function idFromAddress() {
  return new URLSearchParams(window.location.search).get("id") || "";
}

function renderState(title, text, { alert = false } = {}) {
  main.innerHTML = `
    <div class="state-box"${alert ? ' role="alert"' : ""}>
      <h2>${escapeHtml(title)}</h2>
      <p>${escapeHtml(text)}</p>
      <div class="actions">
        <a class="btn btn-primary" href="/pages/browse.html">Browse all reports</a>
        <a class="btn btn-secondary" href="/">Back to home</a>
      </div>
    </div>`;
}

function renderLoading() {
  main.innerHTML = '<p class="loading">Loading this report…</p>';
}

function statusButtons(item, statuses) {
  return statuses
    .map((status) => {
      const pressed = status === item.status;
      return `<button type="button" class="btn btn-secondary" data-status="${escapeHtml(status)}"
        aria-pressed="${pressed}">${escapeHtml(status)}</button>`;
    })
    .join("");
}

function renderItem(item, statuses) {
  document.title = `${item.name} · Campus Lost & Found`;
  main.innerHTML = `
    <article class="detail-layout" aria-labelledby="item-title">
      <div class="panel">
        <div class="badges">${typeBadge(item.type)}${statusBadge(item.status)}</div>
        <h1 class="detail-title" id="item-title">${escapeHtml(item.name)}</h1>
        <p class="meta">${categoryIcon(item.category)}<span>${escapeHtml(item.category)}</span></p>
        <h2 class="fieldset-title">Description</h2>
        <p>${escapeHtml(item.description)}</p>
        <dl class="detail-list">
          <div><dt>Where</dt><dd>${escapeHtml(item.location)}</dd></div>
          <div><dt>Date</dt><dd>${escapeHtml(formatDate(item.date))}</dd></div>
          <div><dt>Contact</dt><dd>${escapeHtml(item.contact)}</dd></div>
          <div><dt>Reference</dt><dd>#${escapeHtml(item.id)}</dd></div>
        </dl>
      </div>
      <aside class="panel report-aside" aria-labelledby="status-title">
        <h2 class="fieldset-title" id="status-title">Status</h2>
        <div class="status-actions" role="group" aria-label="Change status">
          ${statusButtons(item, statuses)}
        </div>
        <p class="status-explain" id="status-explain">${escapeHtml(STATUS_HELP[item.status] || "")}</p>
        <p class="small"><a class="text-link" href="/pages/browse.html">← Back to browse</a></p>
      </aside>
    </article>`;

  main.querySelector(".status-actions").addEventListener("click", (event) => {
    const button = event.target.closest("button[data-status]");
    if (button) {
      changeStatus(item, button.dataset.status, statuses);
    }
  });
}

let saving = false;

async function changeStatus(item, nextStatus, statuses) {
  if (saving || nextStatus === item.status) {
    return;
  }
  saving = true;
  const buttons = [...main.querySelectorAll(".status-actions button")];
  buttons.forEach((button) => {
    button.disabled = true;
  });

  try {
    const data = await api.updateStatus(item.id, nextStatus);
    showToast(`Status changed to ${nextStatus}.`, "success");
    renderItem(data.item, statuses);
    main.querySelector(`button[data-status="${nextStatus}"]`).focus();
  } catch (error) {
    showToast(describeError(error), "error");
    buttons.forEach((button) => {
      button.disabled = false;
    });
  } finally {
    saving = false;
  }
}

async function init() {
  const id = idFromAddress();
  if (!ID_PATTERN.test(id)) {
    renderState("This report link is not valid", "Open a report from the browse page to see its details.", {
      alert: true,
    });
    return;
  }

  renderLoading();
  try {
    const [meta, data] = await Promise.all([loadMeta(), api.getItem(id)]);
    renderItem(data.item, meta.statuses);
  } catch (error) {
    if (error instanceof ApiError && error.status === 404) {
      renderState("Report not found", `No report with reference #${id} exists.`);
    } else if (error instanceof ApiError && error.status === 400) {
      renderState("This report link is not valid", describeError(error), { alert: true });
    } else {
      renderState("This report could not be loaded", describeError(error), { alert: true });
    }
  }
}

if (main) {
  init();
}
