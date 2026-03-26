const ROWS = 5;
const COLS = 10;
const PRICE = 150;
const shows = [
  { id: 1, title: "Avengers", time: "10:00 AM", hall: "Hall A" },
  { id: 2, title: "Inception", time: "1:30 PM", hall: "Hall B" },
  { id: 3, title: "Interstellar", time: "6:45 PM", hall: "Hall C" }
];

const state = {
  selectedShowId: 1,
  selectedSeats: [],
  wasmReady: false,
  api: null,
  lastReceipt: "",
  lastLookup: ""
};

const elements = {
  showsGrid: document.getElementById("showsGrid"),
  seatMap: document.getElementById("seatMap"),
  selectedShowTitle: document.getElementById("selectedShowTitle"),
  customerName: document.getElementById("customerName"),
  seatCount: document.getElementById("seatCount"),
  summaryShow: document.getElementById("summaryShow"),
  summarySeats: document.getElementById("summarySeats"),
  summaryAmount: document.getElementById("summaryAmount"),
  bookingMessage: document.getElementById("bookingMessage"),
  bookingForm: document.getElementById("bookingForm"),
  lookupForm: document.getElementById("lookupForm"),
  lookupId: document.getElementById("lookupId"),
  lookupResult: document.getElementById("lookupResult"),
  receiptCard: document.getElementById("receiptCard"),
  reportGrid: document.getElementById("reportGrid"),
  totalBookingsMetric: document.getElementById("totalBookingsMetric"),
  bookedSeatsMetric: document.getElementById("bookedSeatsMetric"),
  totalSeatsMetric: document.getElementById("totalSeatsMetric"),
  systemStatus: document.getElementById("systemStatus")
};

function updateSystemStatus(message, type = "") {
  elements.systemStatus.textContent = message;
  elements.systemStatus.className = `helper-text${type ? ` ${type}` : ""}`;
}

function setControlsDisabled(disabled) {
  [
    ...document.querySelectorAll("button"),
    elements.customerName,
    elements.seatCount,
    elements.lookupId
  ].forEach((element) => {
    if (element) {
      element.disabled = disabled;
    }
  });
}

function getSelectedShow() {
  return shows.find((show) => show.id === state.selectedShowId);
}

function formatSeatLabel(row, col) {
  return `${String.fromCharCode(65 + row)}${col + 1}`;
}

function getSelectedSeatLabels() {
  return state.selectedSeats.map(({ row, col }) => formatSeatLabel(row, col));
}

function escapeHtml(text) {
  return text
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;");
}

function detailsTextToMarkup(text) {
  return text
    .split("\n")
    .map((line) => `<p>${escapeHtml(line)}</p>`)
    .join("");
}

function isSuccessDetails(text) {
  return text.startsWith("Booking ID:");
}

function extractField(text, label) {
  const match = text.match(new RegExp(`${label}:\\s*(.+)`));
  return match ? match[1] : "";
}

function parseBookingId(text) {
  const raw = extractField(text, "Booking ID");
  return raw ? Number(raw) : null;
}

async function syncPersistentStorage(populate) {
  return new Promise((resolve, reject) => {
    Module.FS.syncfs(populate, (error) => {
      if (error) {
        reject(error);
        return;
      }
      resolve();
    });
  });
}

async function setupWasmBackend() {
  updateSystemStatus("Loading C/WASM backend...");
  setControlsDisabled(true);

  window.handleWasmRuntimeReady = async () => {
    try {
      try {
        Module.FS.mkdir("/data");
      } catch (error) {
      }

      try {
        Module.FS.mount(Module.FS.filesystems.IDBFS, {}, "/data");
      } catch (error) {
      }

      Module.FS.chdir("/data");
      await syncPersistentStorage(true);

      state.api = {
        initializeSystem: Module.cwrap("initializeSystem", null, []),
        syncStateFromFile: Module.cwrap("syncStateFromFile", null, []),
        getShowName: Module.cwrap("getShowName", "string", ["number"]),
        getSeatStatus: Module.cwrap("getSeatStatus", "number", ["number", "number", "number"]),
        getBookedSeatCount: Module.cwrap("getBookedSeatCount", "number", ["number"]),
        getBookingCount: Module.cwrap("getBookingCount", "number", []),
        getTotalSeatsPerShow: Module.cwrap("getTotalSeatsPerShow", "number", []),
        createBookingFromCsv: Module.cwrap("createBookingFromCsv", "string", ["string", "number", "string"]),
        getBookingDetails: Module.cwrap("getBookingDetails", "string", ["number"])
      };

      state.api.initializeSystem();
      state.wasmReady = true;
      setControlsDisabled(false);
      updateSystemStatus("C/WASM backend loaded. Bookings are now backed by the compiled C application.", "success");
      render();
    } catch (error) {
      updateSystemStatus("The C/WASM backend could not initialize persistent storage.", "error");
      console.error(error);
    }
  };

  if (window.__wasmRuntimeReady) {
    await window.handleWasmRuntimeReady();
  }
}

function renderShows() {
  elements.showsGrid.innerHTML = shows.map((show) => {
    const activeClass = show.id === state.selectedShowId ? "active" : "";
    const booked = countBookedSeats(show.id);

    return `
      <article class="show-card ${activeClass}">
        <div class="show-meta">
          <div>
            <p class="eyebrow">Show ${show.id}</p>
            <h3>${show.title}</h3>
          </div>
          <span class="tag">Rs. ${PRICE}</span>
        </div>
        <p>${show.title} is available with a 5 x 10 seating layout for this assignment demo.</p>
        <div class="show-details">
          <span>${show.time}</span>
          <span>${show.hall}</span>
          <span>${booked}/50 booked</span>
        </div>
        <button class="button secondary" type="button" data-show-id="${show.id}">Select Show</button>
      </article>
    `;
  }).join("");

  elements.showsGrid.querySelectorAll("[data-show-id]").forEach((button) => {
    button.addEventListener("click", () => {
      state.selectedShowId = Number(button.dataset.showId);
      state.selectedSeats = [];
      render();
    });
  });
}

function renderSeatMap() {
  if (!state.wasmReady) {
    elements.selectedShowTitle.textContent = "Loading show data...";
    elements.seatMap.innerHTML = "<p class=\"helper-text\">The C backend is still starting.</p>";
    return;
  }

  const selectedShow = getSelectedShow();
  elements.selectedShowTitle.textContent = `${selectedShow.title} | ${selectedShow.time} | ${selectedShow.hall}`;

  const showIndex = selectedShow.id - 1;
  const rowsMarkup = Array.from({ length: ROWS }, (_, row) => {
    const seatsMarkup = Array.from({ length: COLS }, (_, col) => {
      const isBooked = state.api.getSeatStatus(showIndex, row, col) === 1;
      const isSelected = state.selectedSeats.some((seat) => seat.row === row && seat.col === col);
      const statusClass = isBooked ? "booked" : isSelected ? "selected" : "available";
      const label = formatSeatLabel(row, col);

      return `
        <button
          class="seat ${statusClass}"
          type="button"
          data-row="${row}"
          data-col="${col}"
          aria-pressed="${isSelected}"
          ${isBooked ? "disabled" : ""}
        >
          ${label}
        </button>
      `;
    }).join("");

    return `
      <div class="seat-row">
        <span class="row-label">${String.fromCharCode(65 + row)}</span>
        ${seatsMarkup}
      </div>
    `;
  }).join("");

  elements.seatMap.innerHTML = rowsMarkup;
  elements.seatMap.querySelectorAll(".seat.available, .seat.selected").forEach((button) => {
    button.addEventListener("click", () => toggleSeatSelection(Number(button.dataset.row), Number(button.dataset.col)));
  });
}

function toggleSeatSelection(row, col) {
  const existingIndex = state.selectedSeats.findIndex((seat) => seat.row === row && seat.col === col);

  if (existingIndex >= 0) {
    state.selectedSeats.splice(existingIndex, 1);
    render();
    return;
  }

  const requestedSeatCount = Number(elements.seatCount.value || "0");
  if (requestedSeatCount > 0 && state.selectedSeats.length >= requestedSeatCount) {
    setBookingMessage(`You requested ${requestedSeatCount} seat(s). Remove one before selecting another.`, "error");
    return;
  }

  if (state.selectedSeats.length >= 10) {
    setBookingMessage("You can only book up to 10 seats in one booking.", "error");
    return;
  }

  state.selectedSeats.push({ row, col });
  setBookingMessage("", "");
  render();
}

function renderSummary() {
  const selectedShow = getSelectedShow();
  const seatLabels = getSelectedSeatLabels();

  elements.summaryShow.textContent = `${selectedShow.id}. ${selectedShow.title}`;
  elements.summarySeats.textContent = seatLabels.length ? seatLabels.join(", ") : "None";
  elements.summaryAmount.textContent = `Rs. ${seatLabels.length * PRICE}`;
}

function renderReceipt() {
  if (!state.lastReceipt) {
    elements.receiptCard.innerHTML = "<p>No booking confirmed yet.</p>";
    return;
  }

  elements.receiptCard.innerHTML = detailsTextToMarkup(state.lastReceipt);
}

function renderLookupResult(text = state.lastLookup) {
  if (!text) {
    elements.lookupResult.innerHTML = "<p>No booking searched yet.</p>";
    return;
  }

  elements.lookupResult.innerHTML = detailsTextToMarkup(text);
}

function countBookedSeats(showId) {
  if (!state.wasmReady) {
    return 0;
  }

  return state.api.getBookedSeatCount(showId - 1);
}

function renderReport() {
  const totalSeats = state.wasmReady ? state.api.getTotalSeatsPerShow() : ROWS * COLS;

  elements.reportGrid.innerHTML = shows.map((show) => {
    const booked = countBookedSeats(show.id);
    const available = totalSeats - booked;
    const occupancy = ((booked * 100) / totalSeats).toFixed(2);

    return `
      <article class="report-card">
        <header>
          <div>
            <p class="eyebrow">Show ${show.id}</p>
            <h3>${show.title}</h3>
          </div>
          <strong>${occupancy}%</strong>
        </header>
        <div class="occupancy-bar">
          <div class="occupancy-fill" style="width: ${occupancy}%"></div>
        </div>
        <div class="metric-line"><span>Total Seats</span><strong>${totalSeats}</strong></div>
        <div class="metric-line"><span>Booked Seats</span><strong>${booked}</strong></div>
        <div class="metric-line"><span>Available Seats</span><strong>${available}</strong></div>
      </article>
    `;
  }).join("");

  const totalBookedSeats = shows.reduce((sum, show) => sum + countBookedSeats(show.id), 0);
  elements.totalBookingsMetric.textContent = state.wasmReady ? state.api.getBookingCount() : "0";
  elements.bookedSeatsMetric.textContent = totalBookedSeats;
  elements.totalSeatsMetric.textContent = shows.length * totalSeats;
}

function setBookingMessage(message, type) {
  elements.bookingMessage.textContent = message;
  elements.bookingMessage.className = `helper-text${type ? ` ${type}` : ""}`;
}

function validateBooking(name, seatCount) {
  if (!name.trim()) {
    return "Customer name is required.";
  }

  if (!Number.isInteger(seatCount) || seatCount <= 0 || seatCount > 10) {
    return "Seat count must be between 1 and 10.";
  }

  if (state.selectedSeats.length !== seatCount) {
    return `Select exactly ${seatCount} seat(s) before confirming the booking.`;
  }

  return "";
}

async function handleBookingSubmit(event) {
  event.preventDefault();

  if (!state.wasmReady) {
    setBookingMessage("The C/WASM backend is still loading.", "error");
    return;
  }

  const name = elements.customerName.value.trim();
  const seatCount = Number(elements.seatCount.value);
  const validationMessage = validateBooking(name, seatCount);

  if (validationMessage) {
    setBookingMessage(validationMessage, "error");
    return;
  }

  const selectedShow = getSelectedShow();
  const showIndex = selectedShow.id - 1;
  const seatCsv = state.selectedSeats.map(({ row, col }) => row * COLS + col).join(",");
  const result = state.api.createBookingFromCsv(name, showIndex, seatCsv);

  if (!isSuccessDetails(result)) {
    setBookingMessage(result, "error");
    state.api.syncStateFromFile();
    render();
    return;
  }

  await syncPersistentStorage(false);
  state.api.syncStateFromFile();

  state.selectedSeats = [];
  elements.bookingForm.reset();
  state.lastReceipt = result;
  state.lastLookup = result;
  setBookingMessage(`Booking confirmed. Your Booking ID is ${parseBookingId(result)}.`, "success");
  render();
}

function handleLookupSubmit(event) {
  event.preventDefault();

  if (!state.wasmReady) {
    renderLookupResult("The C/WASM backend is still loading.");
    return;
  }

  const id = Number(elements.lookupId.value);
  state.lastLookup = state.api.getBookingDetails(id);
  renderLookupResult();
}

function render() {
  renderShows();
  renderSeatMap();
  renderSummary();
  renderReceipt();
  renderReport();
}

elements.bookingForm.addEventListener("submit", handleBookingSubmit);
elements.lookupForm.addEventListener("submit", handleLookupSubmit);
elements.seatCount.addEventListener("input", () => {
  const requested = Number(elements.seatCount.value || "0");
  if (requested > 0 && state.selectedSeats.length > requested) {
    state.selectedSeats = state.selectedSeats.slice(0, requested);
  }
  renderSummary();
  renderSeatMap();
});

setupWasmBackend();
render();
