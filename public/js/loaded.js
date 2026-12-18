const linesContainer = document.getElementById("lines-container");

function addLineEntry(courseName, lineName, lineDate, reservationCount, totalStudents, is_reserved) {
  let temp = document.getElementById("line-template");
  let clon = temp.content.cloneNode(true);
  clon.querySelector(".line-entry-course").textContent = courseName;
  clon.querySelector(".line-entry-name").textContent = lineName;
  clon.querySelector(".line-entry-date").textContent = lineDate;
  clon.querySelector(".line-entry-student-number").textContent = `${reservationCount}/${totalStudents}`;
  clon.querySelector(".line-entry").dataset.state = is_reserved ? "enrolled" : "not-enrolled";
  console.log(is_reserved);
  linesContainer.appendChild(clon);
}

function getLines() {
  fetch('/api/get_lines', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      initData: tg.initData
    })
  }).then(res => {
    return res.json();
  }).then(data => {
    if (data.status !== "success") {
      throw new Error(data.message || "Unknown server error");
    }
    linesContainer.innerHTML = ''; // clearing
    data.lines.forEach(line => {
      addLineEntry(
        line.course_name,
        line.line_name,
        line.defence_date,
        line.reservation_count,
        line.total_students,
        line.is_reserved
      )
    });
  }).catch(error => {
    console.error("Failed to retireve data: ", error);
    Telegram.WebApp.showAlert("Failed to get line data! " + error);
  });
}

const registerInfo = document.getElementById("registerInfo");
const registerDialog = document.getElementById("registerDialog");

function openRegisterDialog(adminUsername) {
  registerInfo.innerText = "Note: ask @" + adminUsername + " for group password";
  registerDialog.showModal();
}

function register() {
  const group_password = document.getElementById("groupPassword");
  const firstName = document.getElementById("firstName");
  const lastName = document.getElementById("lastName");

  fetch('/api/register', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      initData: tg.initData,
      group_password: group_password.value,
      first_name: firstName.value.trim(),
      last_name: lastName.value.trim()
    })
  }).then(res => {
    return res.json();
  }).then(data => {
    if (data.status === "wrong") {
      Telegram.WebApp.showAlert(data.message);
    }
    if (data.status === "success") {
      registerDialog.close();
      Telegram.WebApp.showAlert("Successfully registered!");
    }
    throw new Error(data.message || "Unknown server error");
  }).catch(error => {
    console.error("Failed to send: ", error);
    Telegram.WebApp.showAlert("Failed to register!: " + error);
  });
}

const newLineDialog = document.getElementById("newLineDialog");

function openLineDialog() {
  newLineDialog.showModal();
}

function redirectLine(lineId, isGroupWork) {
  window.location.href = "/line?line_id=" + lineId + "&is_group_work=" + isGroupWork;
}

document.getElementById("newLineForm").addEventListener("submit", async (e) => {
  e.preventDefault(); // Only reached once `required` passes
  createLine();
});

function createLine() {
  const courseName = document.getElementById("courseName").value;
  const lineName = document.getElementById("lineName").value;
  const isGroupWork = document.getElementById("isGroupWork").checked;
  const defenceDate = document.getElementById("defenceDate").value;

  fetch('/api/new_line', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      initData: tg.initData,
      course_name: courseName,
      line_name: lineName,
      is_group_work: isGroupWork,
      defence_date: defenceDate
    })
  }).then(res => {
    return res.json();
  }).then(data => {
    if (data.status !== "success") {
      throw new Error(data.message || "Unknown server error");
    }
    Telegram.WebApp.showAlert(data.message);
    getLines();
  }).catch(error => {
    console.error("Failed to send: ", error);
    Telegram.WebApp.showAlert("Server error: " + error.message);
  });

  newLineDialog.close();
}

const lineBox = document.getElementById("line-box");
const backdrop = document.getElementById("backdrop");

let startY = 0;
let currentY = 0;
let startTime = 0;
let gestureMode = null; // "drag" | "scroll" | null

function setLineBoxState(next) {
  lineBox.style.transform = "";
  lineBox.dataset.state = next;
  backdrop.dataset.state = next;
}

function openCloseLineBox() {
  const next = lineBox.dataset.state === "visible" ? "hidden" : "visible";
  setLineBoxState(next);
}

lineBox.addEventListener("touchstart", (e) => {
  if (lineBox.dataset.state !== "visible" || e.touches.length !== 1) return;

  startY = e.touches[0].clientY;
  currentY = 0;
  startTime = Date.now();
  gestureMode = e.target.closest(".drag-handle") ? "drag" : null;
}, { passive: true });

lineBox.addEventListener("touchmove", (e) => {
  if (lineBox.dataset.state !== "visible" || e.touches.length !== 1) return;

  const deltaY = e.touches[0].clientY - startY;

  if (gestureMode === null && Math.abs(deltaY) > 5) {
    gestureMode = (deltaY > 0 && lineBox.scrollTop <= 0) ? "drag" : "scroll";
  }

  if (gestureMode !== "drag") return;

  if (e.cancelable) e.preventDefault();

  currentY = Math.max(0, deltaY);
  lineBox.classList.add("dragging");
  lineBox.style.transform = `translate3d(0, ${currentY}px, 0)`;
}, { passive: false });

function finishTouch() {
  if (gestureMode !== "drag") {
    gestureMode = null;
    return;
  }

  gestureMode = null;
  lineBox.classList.remove("dragging");
  lineBox.style.transform = "";

  const elapsed = Math.max(Date.now() - startTime, 1);
  const velocity = currentY / elapsed;

  if (currentY > 120 || (currentY > 40 && velocity > 0.45)) {
    setLineBoxState("hidden");
  }
}

lineBox.addEventListener("touchend", finishTouch);
lineBox.addEventListener("touchcancel", finishTouch);
