// forms.js
// Shared logic for the lost-item and found-item report forms.
// Each page marks its form with data-report-type="Lost" or "Found".
//
// Validation happens in two places:
//   1. A quick check in the browser, so obvious gaps are reported without a round trip.
//   2. The C++ backend, which is authoritative. Its messages are shown as they are.
// The browser check uses the same wording as the backend.

import { api } from "./api.js";
import { loadMeta, fillSelect, describeError, escapeHtml, showToast } from "./app.js";

const form = document.querySelector("form[data-report-type]");

// Today's date as the server sees it (from /api/meta). Set once the settings load.
let serverToday = null;

// Maps a backend message to the form field it describes.
// The message starts with the field name, for example "Date must use ...".
const FIELD_PREFIXES = [
  ["Name", "name"],
  ["Category", "category"],
  ["Description", "description"],
  ["Location", "location"],
  ["Date", "date"],
  ["Contact", "contact"],
];

function fieldForMessage(message) {
  const match = FIELD_PREFIXES.find(([prefix]) => message.startsWith(prefix));
  return match ? match[1] : null;
}

// Wording copied from backend/validation.cpp so both layers say the same thing.
const REQUIRED_MESSAGES = {
  name: "Name is required.",
  category: "Category is required.",
  description: "Description is required.",
  location: "Location is required.",
  date: "Date is required.",
  contact: "Contact information is required.",
};

function fieldWrapper(field) {
  return form.querySelector(`[data-field="${field}"]`);
}

function clearErrors() {
  for (const wrapper of form.querySelectorAll("[data-field]")) {
    wrapper.classList.remove("has-error");
    const input = wrapper.querySelector("input, select, textarea");
    if (input) {
      input.removeAttribute("aria-invalid");
    }
    const text = wrapper.querySelector(".error-text");
    if (text) {
      text.textContent = "";
    }
  }
  summary.classList.remove("show");
  summary.innerHTML = "";
}

function markField(field, message) {
  const wrapper = fieldWrapper(field);
  if (!wrapper) {
    return;
  }
  wrapper.classList.add("has-error");
  const input = wrapper.querySelector("input, select, textarea");
  if (input) {
    input.setAttribute("aria-invalid", "true");
  }
  const text = wrapper.querySelector(".error-text");
  if (text) {
    text.textContent = message;
  }
}

// The summary box lists every problem and receives focus, so screen readers announce it.
const summary = document.getElementById("form-summary");

function showSummary(heading, messages) {
  const items = messages.map((message) => `<li>${escapeHtml(message)}</li>`).join("");
  summary.innerHTML = `<h3>${escapeHtml(heading)}</h3>${items ? `<ul>${items}</ul>` : ""}`;
  summary.classList.add("show");
  summary.focus();
}

function setBusy(busy) {
  const button = form.querySelector('button[type="submit"]');
  button.disabled = busy;
  button.setAttribute("aria-busy", String(busy));
  button.textContent = busy ? "Sending…" : button.dataset.label;
}

function collectReport() {
  const read = (name) => form.elements[name].value.trim();
  return {
    name: read("name"),
    category: form.elements.category.value,
    description: read("description"),
    location: read("location"),
    date: read("date"),
    contact: read("contact"),
  };
}

// Checks the same rules the backend checks, for quick feedback only.
function browserProblems(report, today) {
  const problems = [];
  for (const [field, message] of Object.entries(REQUIRED_MESSAGES)) {
    if (!report[field]) {
      problems.push({ field, message });
    }
  }
  if (report.date && today && report.date > today) {
    problems.push({ field: "date", message: "Date cannot be in the future." });
  }
  return problems;
}

function showProblems(problems, heading) {
  for (const problem of problems) {
    if (problem.field) {
      markField(problem.field, problem.message);
    }
  }
  showSummary(heading, problems.map((problem) => problem.message));
  const firstField = problems.find((problem) => problem.field);
  if (firstField) {
    const input = fieldWrapper(firstField.field).querySelector("input, select, textarea");
    input.focus();
  }
}

function showSuccess(item) {
  form.hidden = true;
  const panel = document.getElementById("success-panel");
  const isLost = item.type === "Lost";
  panel.querySelector("[data-success-text]").textContent = isLost
    ? `Report #${item.id} is saved. Someone who finds "${item.name}" will be able to find it in the browse page.`
    : `Report #${item.id} is saved. Thank you for looking out for a fellow student.`;
  panel.querySelector("[data-success-view]").href = `/pages/item.html?id=${encodeURIComponent(item.id)}`;
  panel.classList.add("show");
  panel.focus();
  showToast(`Report #${item.id} saved.`, "success");
}

function resetForNewReport() {
  form.reset();
  clearErrors();
  setDateLimit(serverToday);
  document.getElementById("success-panel").classList.remove("show");
  form.hidden = false;
  form.elements.name.focus();
}

function setDateLimit(today) {
  const date = form.elements.date;
  if (today) {
    date.max = today;
  }
}

async function onSubmit(event) {
  event.preventDefault();
  clearErrors();

  const report = collectReport();
  const quickProblems = browserProblems(report, serverToday);
  if (quickProblems.length > 0) {
    showProblems(quickProblems, "Please check these details");
    return;
  }

  setBusy(true);
  try {
    const data = await api.createItem({ ...report, type: form.dataset.reportType });
    showSuccess(data.item);
  } catch (error) {
    if (error.kind === "http" && error.status === 400) {
      // Show the backend's own messages, including ones the browser check cannot make.
      const problems = error.details.map((message) => ({ field: fieldForMessage(message), message }));
      showProblems(problems, error.message);
    } else {
      showSummary("Your report was not saved", [describeError(error)]);
      if (error.kind === "http" && error.details.length > 0) {
        summary.querySelector("ul").insertAdjacentHTML(
          "beforeend",
          error.details.map((detail) => `<li>${escapeHtml(detail)}</li>`).join("")
        );
      }
    }
  } finally {
    setBusy(false);
  }
}

async function init() {
  const button = form.querySelector('button[type="submit"]');
  button.dataset.label = button.textContent;

  form.addEventListener("submit", onSubmit);
  form.querySelectorAll("input, select, textarea").forEach((input) => {
    input.addEventListener("input", () => {
      const wrapper = input.closest("[data-field]");
      if (wrapper && wrapper.classList.contains("has-error")) {
        wrapper.classList.remove("has-error");
        input.removeAttribute("aria-invalid");
        wrapper.querySelector(".error-text").textContent = "";
      }
    });
  });

  document.getElementById("report-again").addEventListener("click", resetForNewReport);

  try {
    const meta = await loadMeta();
    fillSelect(form.elements.category, meta.categories, { placeholder: "Choose a category" });
    serverToday = meta.today;
    setDateLimit(meta.today);
  } catch (error) {
    showSummary("The form could not load its settings", [describeError(error)]);
    button.disabled = true;
  }
}

if (form) {
  init();
}
