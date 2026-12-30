let userCount = -1;
let adminUsername = "";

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

function register(groupPassword, firstName, lastName) {
  fetch('api/register', {
    method: "POST",
    headers: {
      'Content-Type': "application/json"
    },
    body: JSON.stringify({
      initData: tg.initData,
      group_password: groupPassword,
      first_name: firstName,
      last_name: lastName
    })
  }).then(res => {
    return res.json();
  }).then(data => {
    if (data.status !== "success") {
      throw new Error(data.message || "Unknown server error");
    }
    Telegram.WebApp.showAlert("Successfully registered!");
    loadingScreen.dataset.state = "visible";
    appOpened();
  }).catch(error => {
    console.error("Failed to register: ", error);
    Telegram.WebApp.showAlert("Failed to register! Try again: " + error);
    document.body.inert = false;
    loadingScreen.dataset.state = "visible";
    appOpened();
  });
}

const registerDialog = document.getElementById("register-dialog");

function appOpened() {
  fetch('api/app_opened', {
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
    if (data.status === "register") {
      adminUsername = data.admin_username;
      loadingScreen.dataset.state = "hidden";
      registerDialog.showModal();
      
      let form = document.getElementById("register-form");
      form.querySelector("article p").innerText = "To get the group password, contact @" + adminUsername;
      form.onsubmit = (e) => {

        let formData = Object.fromEntries(new FormData(form));

        register(formData.group_password, formData.first_name, formData.last_name);
      };
      return;
    }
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
    return loadScript("js/loaded.js?v=1", "loaded-script");
  }).catch(error => {
    console.error("Failed to send: ", error.message || String(error));
    Telegram.WebApp.showAlert(error.message);
  });
}
if (userId) {
  appOpened();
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
