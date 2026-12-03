
import { initializeApp } from
  "https://www.gstatic.com/firebasejs/12.7.0/firebase-app.js";

import {
  getDatabase,
  ref,
  onValue,
  set
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-database.js";

import {
  getAuth,
  signInAnonymously
} from "https://www.gstatic.com/firebasejs/12.7.0/firebase-auth.js";

// =====================================================
// PAULENE FIREBASE CONFIGURATION
// =====================================================

const firebaseConfig = {
  apiKey: "AIzaSyBNI3pcIJ-KY76QxgVEs-WRBn6yXtMZ3-4",
  authDomain: "paulene-15bb9.firebaseapp.com",
  databaseURL: "https://paulene-15bb9-default-rtdb.europe-west1.firebasedatabase.app",
  projectId: "paulene-15bb9",
  storageBucket: "paulene-15bb9.firebasestorage.app",
  messagingSenderId: "505026159895",
  appId: "1:505026159895:web:24d2b27d11416b4587c352",
  measurementId: "G-H4Q8E1KNTR"
};

// =====================================================
// INITIALIZE FIREBASE
// =====================================================

const firebaseApp = initializeApp(firebaseConfig);
const database = getDatabase(firebaseApp);
const auth = getAuth(firebaseApp);

const sensorReference = ref(database, "ESP32_Data");
const connectionReference = ref(database, ".info/connected");

// Relay references
const relay1ControlRef = ref(database, "Relay_Control/relay1");
const relay2ControlRef = ref(database, "Relay_Control/relay2");

const relay1StatusRef = ref(database, "Relay_Status/relay1");
const relay2StatusRef = ref(database, "Relay_Status/relay2");

// =====================================================
// HTML ELEMENTS
// =====================================================

const temperatureValue = document.getElementById("temperatureValue");
const humidityValue = document.getElementById("humidityValue");
const totalRecords = document.getElementById("totalRecords");

const graphDate = document.getElementById("graphDate");
const historyDate = document.getElementById("historyDate");
const historyTable = document.getElementById("historyTable");

const historyContent = document.getElementById("historyContent");
const toggleHistory = document.getElementById("toggleHistory");

const connectionDot = document.getElementById("connectionDot");
const connectionText = document.getElementById("connectionText");
const currentDateTime = document.getElementById("currentDateTime");

const relay1Status = document.getElementById("relay1Status");
const relay2Status = document.getElementById("relay2Status");

const relay1Button = document.getElementById("relay1Button");
const relay2Button = document.getElementById("relay2Button");

const relayMessage = document.getElementById("relayMessage");

// =====================================================
// VARIABLES
// =====================================================

let allRecords = [];
let sensorChart = null;
let historyVisible = true;

let relay1CurrentState = false;
let relay2CurrentState = false;

let relay1Ready = false;
let relay2Ready = false;

// Prevent relay controls before Firebase status arrives
relay1Button.disabled = true;
relay2Button.disabled = true;

// =====================================================
// DATE AND TIME DISPLAY
// =====================================================

function updateClock() {

  const now = new Date();

  currentDateTime.textContent = now.toLocaleString("en-PH", {
    timeZone: "Asia/Manila",
    year: "numeric",
    month: "long",
    day: "numeric",
    hour: "2-digit",
    minute: "2-digit",
    second: "2-digit",
    hour12: true
  });

}

updateClock();
setInterval(updateClock, 1000);

// =====================================================
// DEFAULT DATE
// =====================================================

function getTodayDate() {

  return new Intl.DateTimeFormat("en-CA", {
    timeZone: "Asia/Manila",
    year: "numeric",
    month: "2-digit",
    day: "2-digit"
  }).format(new Date());

}

const today = getTodayDate();

graphDate.value = today;
historyDate.value = today;

// =====================================================
// CONNECTION STATUS
// =====================================================

function setConnectionStatus(isOnline) {

  if (isOnline) {

    connectionDot.classList.remove("offline");
    connectionDot.classList.add("online");

    connectionText.textContent = "FIREBASE ONLINE";

  } else {

    connectionDot.classList.remove("online");
    connectionDot.classList.add("offline");

    connectionText.textContent = "FIREBASE OFFLINE";

  }

}

// =====================================================
// FIREBASE AUTHENTICATION
// =====================================================

async function loginToFirebase() {

  try {

    await signInAnonymously(auth);

    console.log("[FIREBASE] Anonymous authentication successful.");

    listenForFirebaseConnection();
    listenForFirebaseData();
    listenForRelayStatus();

    relayMessage.textContent =
      "Connected to Firebase. Waiting for ESP32 relay status.";

  } catch (error) {

    console.error("[FIREBASE AUTH ERROR]", error);

    setConnectionStatus(false);

    connectionText.textContent = "FIREBASE LOGIN FAILED";

    relayMessage.textContent =
      "Firebase login failed. Check Anonymous Authentication.";

  }

}

// =====================================================
// FIREBASE CONNECTION
// =====================================================

function listenForFirebaseConnection() {

  onValue(connectionReference, (snapshot) => {

    setConnectionStatus(snapshot.val() === true);

  }, (error) => {

    console.error("[FIREBASE CONNECTION ERROR]", error);

    setConnectionStatus(false);

  });

}

// =====================================================
// READ FIREBASE SENSOR DATA
// Structure:
// ESP32_Data/YYYY-MM-DD/HH:MM:SS
// =====================================================

function listenForFirebaseData() {

  onValue(sensorReference, (snapshot) => {

    const firebaseData = snapshot.val();

    allRecords = [];

    if (firebaseData && typeof firebaseData === "object") {

      Object.keys(firebaseData).forEach((dateKey) => {

        const dailyRecords = firebaseData[dateKey];

        if (!dailyRecords || typeof dailyRecords !== "object") {
          return;
        }

        Object.keys(dailyRecords).forEach((timeKey) => {

          const record = dailyRecords[timeKey];

          if (
            record &&
            record.temperature !== undefined &&
            record.humidity !== undefined
          ) {

            allRecords.push({

              date: dateKey,
              time: timeKey,

              temperature: Number(record.temperature),
              humidity: Number(record.humidity)

            });

          }

        });

      });

    }

    allRecords.sort((a, b) => {

      const first = `${a.date} ${a.time}`;
      const second = `${b.date} ${b.time}`;

      return first.localeCompare(second);

    });

    updateDashboard();

  }, (error) => {

    console.error("[FIREBASE SENSOR ERROR]", error);

    relayMessage.textContent =
      "Unable to read sensor records from Firebase.";

  });

}

// =====================================================
// UPDATE DASHBOARD
// =====================================================

function updateDashboard() {

  totalRecords.textContent = allRecords.length;

  if (allRecords.length > 0) {

    const latest = allRecords[allRecords.length - 1];

    temperatureValue.textContent =
      latest.temperature.toFixed(1);

    humidityValue.textContent =
      latest.humidity.toFixed(1);

  } else {

    temperatureValue.textContent = "--";
    humidityValue.textContent = "--";

  }

  updateGraph();
  updateHistory();

}

// =====================================================
// FILTER RECORDS BY DATE
// =====================================================

function getSelectedRecords(date) {

  return allRecords.filter(record => record.date === date);

}

// =====================================================
// SENSOR GRAPH
// =====================================================

function updateGraph() {

  const selectedDate = graphDate.value;

  const records = getSelectedRecords(selectedDate);

  const labels = records.map(record => record.time);

  const temperatures = records.map(record => record.temperature);

  const humidities = records.map(record => record.humidity);

  const chartCanvas = document.getElementById("sensorChart");

  if (sensorChart) {
    sensorChart.destroy();
  }

  sensorChart = new Chart(chartCanvas, {

    type: "line",

    data: {

      labels: labels,

      datasets: [

        {

          label: "Temperature (°C)",
          data: temperatures,

          borderColor: "#b96786",
          backgroundColor: "rgba(185, 103, 134, 0.12)",

          borderWidth: 2,
          pointRadius: 3,
          pointHoverRadius: 5,

          tension: 0.3,
          fill: true,

          yAxisID: "temperatureAxis"

        },

        {

          label: "Humidity (%)",
          data: humidities,

          borderColor: "#FFD700",
          backgroundColor: "rgba(255, 215, 0, 0.10)",

          borderWidth: 2,
          pointRadius: 3,
          pointHoverRadius: 5,

          tension: 0.3,
          fill: false,

          yAxisID: "humidityAxis"

        }

      ]

    },

    options: {

      responsive: true,
      maintainAspectRatio: false,

      interaction: {
        mode: "index",
        intersect: false
      },

      plugins: {

        legend: {
          position: "top",
          labels: {
            usePointStyle: true,
            padding: 20
          }
        },

        tooltip: {
          backgroundColor: "#3d3034",
          padding: 12
        }

      },

      scales: {

        x: {

          title: {
            display: true,
            text: "Time"
          },

          grid: {
            color: "#f5e9ed"
          }

        },

        temperatureAxis: {

          type: "linear",
          position: "left",

          title: {
            display: true,
            text: "Temperature (°C)"
          },

          grid: {
            color: "#f5e9ed"
          }

        },

        humidityAxis: {

          type: "linear",
          position: "right",

          title: {
            display: true,
            text: "Humidity (%)"
          },

          min: 0,
          max: 100,

          grid: {
            drawOnChartArea: false
          }

        }

      }

    }

  });

}

// =====================================================
// DATE SELECTORS - SYNCHRONIZED
// =====================================================

graphDate.addEventListener("change", () => {

  historyDate.value = graphDate.value;

  updateGraph();
  updateHistory();

});

historyDate.addEventListener("change", () => {

  graphDate.value = historyDate.value;

  updateGraph();
  updateHistory();

});

// =====================================================
// SENSOR HISTORY TABLE
// =====================================================

function updateHistory() {

  const selectedDate = historyDate.value;

  const records = getSelectedRecords(selectedDate);

  historyTable.innerHTML = "";

  if (records.length === 0) {

    historyTable.innerHTML = `
      <tr>
        <td colspan="4" class="empty-row">
          No sensor records found for this date.
        </td>
      </tr>
    `;

    return;

  }

  records.slice().reverse().forEach(record => {

    const row = document.createElement("tr");

    const dateCell = document.createElement("td");
    const timeCell = document.createElement("td");
    const temperatureCell = document.createElement("td");
    const humidityCell = document.createElement("td");

    dateCell.textContent = record.date;
    timeCell.textContent = record.time;

    temperatureCell.textContent =
      `${record.temperature.toFixed(1)} °C`;

    humidityCell.textContent =
      `${record.humidity.toFixed(1)} %`;

    row.append(
      dateCell,
      timeCell,
      temperatureCell,
      humidityCell
    );

    historyTable.appendChild(row);

  });

}

// =====================================================
// SHOW / HIDE HISTORY
// =====================================================

toggleHistory.addEventListener("click", () => {

  historyVisible = !historyVisible;

  historyContent.style.display =
    historyVisible ? "block" : "none";

  toggleHistory.textContent =
    historyVisible ? "Hide History" : "Show History";

});

// =====================================================
// DISPLAY RELAY STATUS
// =====================================================

function displayRelayStatus(number, isOn) {

  const status = number === 1
    ? relay1Status
    : relay2Status;

  const button = number === 1
    ? relay1Button
    : relay2Button;

  status.textContent = isOn ? "ON" : "OFF";

  status.classList.toggle("on", isOn);

  button.textContent = isOn ? "Turn OFF" : "Turn ON";

  if (number === 1) {

    relay1CurrentState = isOn;
    relay1Ready = true;

  } else {

    relay2CurrentState = isOn;
    relay2Ready = true;

  }

  button.disabled = false;

}

// =====================================================
// LISTEN TO FIREBASE RELAY STATUS
// =====================================================

function listenForRelayStatus() {

  onValue(relay1StatusRef, (snapshot) => {

    const value = snapshot.val();

    if (typeof value === "boolean") {

      displayRelayStatus(1, value);

      console.log("[RELAY 1 STATUS]", value);

    } else {

      relay1Ready = false;
      relay1Button.disabled = true;

      relayMessage.textContent =
        "Relay 1 status is not initialized in Firebase.";

    }

  }, (error) => {

    console.error("[RELAY 1 STATUS ERROR]", error);

    relay1Button.disabled = true;

  });


  onValue(relay2StatusRef, (snapshot) => {

    const value = snapshot.val();

    if (typeof value === "boolean") {

      displayRelayStatus(2, value);

      console.log("[RELAY 2 STATUS]", value);

    } else {

      relay2Ready = false;
      relay2Button.disabled = true;

      relayMessage.textContent =
        "Relay 2 status is not initialized in Firebase.";

    }

  }, (error) => {

    console.error("[RELAY 2 STATUS ERROR]", error);

    relay2Button.disabled = true;

  });

}

// =====================================================
// SEND RELAY COMMAND TO FIREBASE
// =====================================================

async function controlRelay(number, turnOn) {

  const button = number === 1
    ? relay1Button
    : relay2Button;

  const targetRef = number === 1
    ? relay1ControlRef
    : relay2ControlRef;

  const ready = number === 1
    ? relay1Ready
    : relay2Ready;

  if (!ready) {

    relayMessage.textContent =
      `Relay ${number} status is not yet available.`;

    return;

  }

  button.disabled = true;

  relayMessage.textContent =
    `Sending Relay ${number} command to Firebase...`;

  try {

    await set(targetRef, turnOn);

    console.log(
      `[FIREBASE] Relay ${number} command:`,
      turnOn
    );

    relayMessage.textContent =
      `Relay ${number} command sent. Waiting for ESP32 confirmation...`;

  } catch (error) {

    console.error("[RELAY CONTROL ERROR]", error);

    relayMessage.textContent =
      `Relay ${number} command failed: ${error.message}`;

    button.disabled = false;

  }

}

// =====================================================
// RELAY BUTTON EVENTS
// =====================================================

relay1Button.addEventListener("click", () => {

  controlRelay(1, !relay1CurrentState);

});

relay2Button.addEventListener("click", () => {

  controlRelay(2, !relay2CurrentState);

});

// =====================================================
// START FIREBASE
// =====================================================

loginToFirebase();

console.log("[PAULENE] Firebase Dashboard Loaded.");
