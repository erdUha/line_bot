let userCount = -1;

const tg = window.Telegram.WebApp;
tg.ready();
tg.expand();

const userId = tg.initDataUnsafe?.user?.id;
const username = tg.initDataUnsafe?.user?.username;
const firstName = tg.initDataUnsafe?.user?.first_name;
const lastName = tg.initDataUnsafe?.user?.last_name;

const app = document.getElementById("app");

const loadingScreen = document.getElementById("loading-screen");
const reservationsContainer = document.getElementById("reservations-container");
const reservTemplate = document.getElementById("reserv-template");
let domReservEntries;

function initSpots() {
  for (let pos = 1; pos <= userCount; pos++) {
    let clon = reservTemplate.content.cloneNode(true);
    // for free spots
    clon.querySelector(".reserv-entry-position").textContent = pos;
    clon.querySelector(".reserv-entry").onclick = () => {
      console.log(pos);
    };
    reservationsContainer.appendChild(clon);
  }
  domReservEntries = reservationsContainer.querySelectorAll(".reserv-entry-container");
}

if (true)//userId)
{
  fetch('/api/app_opened', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      initData: tg.initData
    })
  }).then(async res => {
    return res.json();
  }).then(data => {
    if (data.status !== "success") {
      throw new Error(data.message || "Unknown server error");
    }
    if (data?.user_count == null) {
      throw new Error("Invalid payload");
    }
    userCount = data.user_count;
    initSpots();
    app.innerHTML = data.page;
    openCloseApp();
    return loadScript("/js/loaded.js?v=7", "loaded-script");
  }).catch(error => {
    console.error("Failed to send: ", error.message || String(error));
    Telegram.WebApp.showAlert(error.message);
  });
} else {
  alert("Not running inside Telegram.");
}

function loadScript(src, id) {
  return new Promise((resolve, reject) => {
    if (id && document.getElementById(id)) {
      resolve(); // Prevent duplicate loading if #app re-renders later
      return;
    }

    const script = document.createElement("script");
    if (id) script.id = id;
    script.src = src;
    script.onload = resolve;
    script.onerror = () => reject(new Error(`Failed to load ${src}`));
    document.body.appendChild(script);
  });
}

const lineBoxLoading = document.getElementById("line-box-loading");

function openCloseApp() {
  loadingScreen.style.transform = "";
  app.style.transform = "";
  //loadingScreen.dataset.state = loadingScreen.dataset.state === "visible" ? "hidden" : "visible";
  app.dataset.state = app.dataset.state === "visible" ? "hidden" : "visible";
  lineBoxLoading.append(loadingScreen);
}
