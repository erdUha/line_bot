const tg = window.Telegram.WebApp;
tg.ready();
tg.expand();

const userId = tg.initDataUnsafe?.user?.id;
const username = tg.initDataUnsafe?.user?.username;
const firstName = tg.initDataUnsafe?.user?.first_name;
const lastName = tg.initDataUnsafe?.user?.last_name;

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
    if (!res.ok) {
      let message;
      let text = await res.text();
      try {
        let data = await JSON.parse(text);
        message = data.message;
      } catch {
        let message = "Unknown server error";
      }
      throw new Error(message);
    }
    return res.text();
  }).then(html => {
    document.getElementById("app").innerHTML = html;
    openCloseApp();
    return loadScript("/js/loaded.js?v=2", "loaded-script");
  }).catch(error => {
    console.error("Failed to send: ", error.message || String(error));
    Telegram.WebApp.showAlert(error.message);
  });
} else
{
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

const loadingScreen = document.getElementById("loading-screen");
const app = document.getElementById("app");

function openCloseApp() {
  loadingScreen.style.transform = "";
  app.style.transform = "";
  loadingScreen.dataset.state = loadingScreen.dataset.state === "visible" ? "hidden" : "visible";
  app.dataset.state = app.dataset.state === "visible" ? "hidden" : "visible";
}
