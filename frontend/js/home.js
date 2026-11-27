// home.js
// Home page: loads the most recent reports from the backend. No sample data.

import { api } from "./api.js";
import { itemCard, describeError, escapeHtml } from "./app.js";

const list = document.getElementById("latest-list");
const note = document.getElementById("latest-note");

function renderEmpty() {
  list.innerHTML = `
    <li class="state-box latest-empty">
      <h3>No reports yet</h3>
      <p>Be the first to report something. It only takes a minute.</p>
      <div class="actions">
        <a class="btn btn-primary" href="/pages/report-lost.html">Report a lost item</a>
        <a class="btn btn-secondary" href="/pages/report-found.html">Report a found item</a>
      </div>
    </li>`;
  note.textContent = "";
}

async function init() {
  list.innerHTML = '<li><span class="loading">Loading the latest reports…</span></li>';
  try {
    const data = await api.listItems();
    // The backend returns oldest first. Show the newest three, newest first.
    const latest = data.items.slice(-3).reverse();
    if (latest.length === 0) {
      renderEmpty();
      return;
    }
    list.innerHTML = latest.map(itemCard).join("");
    note.textContent = `${data.count} report${data.count === 1 ? "" : "s"} so far`;
  } catch (error) {
    list.innerHTML = `<li class="inline-note" role="alert">${escapeHtml(describeError(error))}</li>`;
    note.textContent = "";
  }
}

init();
