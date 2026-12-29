
const linesContainer = document.getElementById("lines-container");

const lineTemplate = document.getElementById("line-template");

function loadLines() {
  fetch('api/get_lines', {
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
      let clon = lineTemplate.content.cloneNode(true);
      clon.querySelector(".line-entry-course").textContent = line.course_name;
      clon.querySelector(".line-entry-group").textContent = 
        line.is_group_work ? "Group Work"
                           : "Individual Work";
      clon.querySelector(".line-entry-name").textContent = line.line_name;
      clon.querySelector(".line-entry-date").textContent = line.defence_date;
      clon.querySelector(".line-entry-day-of-week").textContent = line.day_of_week;
      clon.querySelector(".line-entry-student-number").textContent = `${line.reservation_count}/${line.total_students}`;
      clon.querySelector(".line-entry").dataset.state = line.is_reserved ? "enrolled" : "not-enrolled";
      clon.querySelector(".line-entry").dataset.line_id = line.line_id;
      clon.querySelector(".line-entry").addEventListener("click", () => {
        openLineBox(line.line_id, line.is_group_work, line.course_name, line.line_name, line.is_created_by_me);
      });
      linesContainer.appendChild(clon);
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

registerDialog.close();

function register() {
  const group_password = document.getElementById("groupPassword");
  const firstName = document.getElementById("firstName");
  const lastName = document.getElementById("lastName");

  fetch('api/register', {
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

  fetch('api/new_line', {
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
    loadLines();
  }).catch(error => {
    console.error("Failed to send: ", error);
    Telegram.WebApp.showAlert("Server error: " + error.message);
  });

  newLineDialog.close();
}

const lineBox = document.getElementById("line-box");
const backdrop = document.getElementById("backdrop");
const currentLineIsGroup = document.getElementById("current-line-is-group");
const currentLineCourse = document.getElementById("current-line-course");
const currentLineName = document.getElementById("current-line-name");

const lineBoxOk = document.getElementById("line-box-ok");

const areYouShureDialog = document.getElementById("are-you-shure-dialog");
const lineBoxRemoveLineButton = document.getElementById("line-box-remove-line-button");

function openLineBox(lineId, isGroupWork, courseName, lineName, isCreatedByMe) {
  if (isCreatedByMe) {
    lineBoxRemoveLineButton.dataset.state = "not-loading";
    lineBoxRemoveLineButton.onclick = () => {
      //lineBoxRemoveLineButton.dataset.state = "loading";
      areYouShureDialog.querySelector("#are-you-shure-dialog-accept-button").onclick = () => {
        document.body.inert = true;
        removeLine(lineId);
      };
      areYouShureDialog.showModal();
    };
  } else {
    lineBoxRemoveLineButton.dataset.state = "not-visible";
  }

  lineBox.dataset.state = "visible";
  backdrop.dataset.state = "visible";

  lineBoxOk.classList.add("no-transition");
  lineBoxOk.dataset.state = "hidden";
  void lineBoxOk.offsetHeight;
  lineBoxOk.classList.remove("no-transition");

  lineBoxLoading.classList.add("no-transition");
  lineBoxLoading.dataset.state = "visible";
  void lineBoxLoading.offsetHeight;
  lineBoxLoading.classList.remove("no-transition");

  lineBox.style.transform = "";
  currentLineIsGroup.innerText = isGroupWork ? "Group Work" : "Individual Work";
  currentLineCourse.innerText = courseName;
  currentLineName.innerText = lineName;
  loadReservations(lineId, false);
}


function closeLineBox() {
  lineBox.dataset.state = "hidden";
  backdrop.dataset.state = "hidden";
  lineBoxLoading.dataset.state = "hidden";
  //lineBoxOk.dataset.state = "hidden";
  lineBox.style.transform = "81vh";
}

function removeLine(lineId) {
  fetch('api/remove_line', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      initData: tg.initData,
      line_id: Number(lineId)
    })
  }).then(res => {
    return res.json();
  }).then(data => {
    if (data.status !== "success") {
      throw new Error(data.message || "Unknown server error");
    }
    closeLineBox();
    loadLines();
    document.body.inert = false;
    lineBoxRemoveLineButton.dataset.state = "not-loading";
  }).catch(error => {
    console.error("Failed to remove line: ", error);
    Telegram.WebApp.showAlert("Failed to remove line!: " + error);
    document.body.inert = false;
    lineBoxRemoveLineButton.dataset.state = "not-loading";
  });
}

function updateLines(linesUpdate) {
  linesContainer.innerHTML = ''; // clearing
  linesUpdate.forEach(line => {
    let clon = lineTemplate.content.cloneNode(true);
    clon.querySelector(".line-entry-course").textContent = line.course_name;
    clon.querySelector(".line-entry-group").textContent = 
      line.is_group_work ? "Group Work"
                         : "Individual Work";
    clon.querySelector(".line-entry-name").textContent = line.line_name;
    clon.querySelector(".line-entry-date").textContent = line.defence_date;
    clon.querySelector(".line-entry-day-of-week").textContent = line.day_of_week;
    clon.querySelector(".line-entry-student-number").textContent = `${line.reservation_count}/${line.total_students}`;
    clon.querySelector(".line-entry").dataset.state = line.is_reserved ? "enrolled" : "not-enrolled";
    clon.querySelector(".line-entry").dataset.line_id = line.line_id;
    clon.querySelector(".line-entry").onclick = () => {
      openLineBox(line.line_id, line.is_group_work, line.course_name, line.line_name, line.is_created_by_me);
    };
    linesContainer.appendChild(clon);
  });
}

function setTextDelayed(el, text, delayMs) {
  clearTimeout(el._textTimer);
  if (delayMs <= 0) {
    el.textContent = text;
    return;
  }
  el._textTimer = setTimeout(() => {
    el.textContent = text;
  }, delayMs);
}

const reservEntryRemoveButton = document.getElementById("reserv-entry-remove-button");
const reservEntryEnterButton = document.getElementById("reserv-entry-enter-button");

let currentLoadId = 0;

function loadReservations(lineId, isAnimate) {
  const loadId = ++currentLoadId;
  fetch('api/get_reservations', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      initData: tg.initData,
      line_id: Number(lineId)
    }),
    signal: AbortSignal.timeout(5000)
  }).then(res => {
    return res.json();
  }).then(data => {
    if (currentLoadId !== loadId) return;
    if (data.status !== "success") {
      throw new Error(data.message || "Unknown server error");
    }
    let currentReservEntry = 0;
    let pos = 1;
    let actualPos = 1;

    if (!isAnimate) {
      reservationsContainer.classList.add("no-transition");
    }
    domReservEntries.forEach(entryContainer => {
      const entry = entryContainer.querySelector(".reserv-entry");

      entryContainer.dataset.state = "not-clicked";

      entry.onclick = null;

      const currentPos = pos;

      // for a reserved spot
      if (data.reservations[currentReservEntry] && data.reservations[currentReservEntry].position == pos) {

        let is_actually_reserved_by_you = false;
        const names = [];

        while (data.reservations[currentReservEntry] && data.reservations[currentReservEntry].position == pos) {
          names.push(data.reservations[currentReservEntry].reserved_by);
          if (data.reservations[currentReservEntry].is_reserved_by_you) {
            is_actually_reserved_by_you = true;
          }
          
          currentReservEntry++;
        }

        entry.querySelector(".reserv-entry-name").textContent = names.join("\n");

        if (is_actually_reserved_by_you) {
          entry.onclick = () => {
            entryContainer.dataset.state =
              entryContainer.dataset.state === "clicked" ? "not-clicked" : "clicked";
            domReservEntries.forEach(entryContainerInner => {
              if (entryContainerInner !== entryContainer) {
                entryContainerInner.dataset.state = "not-clicked";
              }
            });
          };

          if (data.is_group_work) {
            // Group work and reserved by you
            entry.dataset.state = "group-occupied-by-you";
            // TODO
          } else {
            // Not group work and reserved by you
            entry.dataset.state = "occupied-by-you";
          }

          entryContainer.append(reservEntryRemoveButton);
          reservEntryRemoveButton.style.display = "flex";

          reservEntryRemoveButton.onclick = () => {
            document.body.inert = true;
            reservEntryRemoveButton.dataset.state = "loading";
            removeReservation(lineId, currentPos);
          };
        } else {

          if (data.is_group_work) {
            // Group work and not reserved by you
            entry.dataset.state = "group-occupied";

            entry.onclick = () => {
              document.body.inert = true;
              entry.dataset.state = "group-loading";
              createReservation(lineId, currentPos, entry);
            };

          } else {
            // Not group work and not reserved by you
            entry.dataset.state = "occupied";
          }
        }

        if (data.is_group_work) {
          entry.querySelector(".reserv-entry-position").textContent = actualPos; 
        } else {
          entry.querySelector(".reserv-entry-position").textContent = pos; 
        }

        actualPos++;
      } else {
        // for a free spot
        if (isAnimate) {
          setTextDelayed(entry.querySelector(".reserv-entry-name"), "", 150);
        } else {
          entry.querySelector(".reserv-entry-name").textContent = "";
        }
        entry.dataset.state = "not-occupied";
        entry.onclick = () => {
          document.body.inert = true;
          entry.dataset.state = "loading";
          createReservation(lineId, currentPos, entry);
        };
        if (data.is_group_work) {
          entry.querySelector(".reserv-entry-position").textContent = "";
        } else {
          entry.querySelector(".reserv-entry-position").textContent = pos; 
        }
      }
      pos++;
    });
    if (!isAnimate) {
      void reservationsContainer.offsetHeight;
      reservationsContainer.classList.remove("no-transition");
    }
    lineBoxOk.dataset.state = "visible";
    lineBoxLoading.dataset.state = "hidden";
    reservEntryRemoveButton.dataset.state = "not-loading"
    document.body.inert = false;

    updateLines(data.lines_update);
    //for (let pos = 1; pos <= userCount; pos++) {
    //  let clon = reservTemplate.content.cloneNode(true);
    //  // only for reserved spots
    //  if (data.reservations[currentReservEntry] && data.reservations[currentReservEntry].position == pos) {
    //    console.log(data.reservations[currentReservEntry]);
    //    clon.querySelector(".reserv-entry-name").textContent = data.reservations[currentReservEntry].reserved_by;
    //    clon.querySelector(".reserv-entry-position").textContent = pos;
    //    clon.querySelector(".reserv-entry").dataset.state = data.reservations[currentReservEntry].is_reserved ? "occupied-by-you" : "occupied";
    //    clon.querySelector(".reserv-entry").onclick = null;
    //    reservationsContainer.appendChild(clon);
    //    currentReservEntry++;
    //    continue;
    //  }
    //  // for free spots
    //  clon.querySelector(".reserv-entry-position").textContent = pos;
    //  clon.querySelector(".reserv-entry").onclick = () => {
    //    console.log(pos);
    //  };
    //  reservationsContainer.appendChild(clon);
    //}
  }).catch(error => {
    console.error("Failed to retireve data: ", error);
    Telegram.WebApp.showAlert("Failed to get reservations data! " + error);

    void reservationsContainer.offsetHeight;
    reservationsContainer.classList.remove("no-transition");
    lineBoxOk.dataset.state = "visible";
    lineBoxLoading.dataset.state = "hidden";
    document.body.inert = false;
    loadLines();
    closeLineBox();
  });
}

function createReservation(lineId, pos, domEntry) {
  fetch('api/new_reservation', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      initData: tg.initData,
      line_id: Number(lineId),
      position: Number(pos)
    })
  }).then(res => {
    return res.json();
  }).then(data => {
    if (data.status !== "success") {
      throw new Error(data.message || "Unknown server error");
    }
    //Telegram.WebApp.showAlert(data.message);
    loadReservations(lineId, true);
  }).catch(error => {
    console.error("Failed to reserve: ", error);
    Telegram.WebApp.showAlert("Failed to reserve! " + error.message);

    document.body.inert = false;
    domEntry.dataset.state = "not-occupied";
  });
}

function removeReservation(lineId, pos) {
  fetch('api/remove_reservation', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      initData: tg.initData,
      line_id: Number(lineId),
      position: Number(pos)
    })
  }).then(res => {
    return res.json();
  }).then(data => {
    if (data.status !== "success") {
      throw new Error(data.message || "Unknown server error");
    }
    //Telegram.WebApp.showAlert(data.message);
    loadReservations(lineId, true);
  }).catch(error => {
    console.error("Failed to remove reservation: ", error);
    Telegram.WebApp.showAlert("Failed to remove reservation! " + error.message);

    document.body.inert = false;
    reservEntryRemoveButton.dataset.state = "not-loading"
  });
}

let startY = 0;
let currentY = 0;
let startTime = 0;
let gestureMode = null; // "drag" | "scroll" | null

// Prevent Telegram Mini App swipe-to-close from hijacking sheet drags
window.Telegram?.WebApp?.disableVerticalSwipes?.();

lineBox.addEventListener("touchstart", (e) => {
  if (lineBox.dataset.state !== "visible" || e.touches.length !== 1) return;

  startY = e.touches[0].clientY;
  currentY = 0;
  startTime = Date.now();
  gestureMode = e.target.closest(".drag-handle") ? "drag" : null;
}, { passive: true });

lineBox.addEventListener("touchmove", (e) => {
  if (lineBox.dataset.state !== "visible" || e.touches.length !== 1) return;

  const touchY = e.touches[0].clientY;
  const deltaY = touchY - startY;

  if (gestureMode === null) {
    if (Math.abs(deltaY) <= 5) return;
    // <= 1 handles fractional DPR scrollTop values on mobile screens
    gestureMode = (deltaY > 0 && lineBoxOk.scrollTop <= 1) ? "drag" : "scroll";
    if (gestureMode === "drag") {
      startY = touchY;
      startTime = Date.now();
    }
  }

  if (gestureMode !== "drag") return;
  if (e.cancelable) e.preventDefault();

  currentY = Math.max(0, touchY - startY);
  lineBox.classList.add("dragging");
  lineBox.style.transform = `translate3d(0, ${currentY}px, 0)`;
}, { passive: false });

function finishTouch(e) {
  const wasDragging = gestureMode === "drag";
  gestureMode = null;

  lineBox.classList.remove("dragging");
  lineBox.style.transform = "";

  if (!wasDragging || e.type === "touchcancel") return;

  const elapsed = Math.max(Date.now() - startTime, 1);
  const velocity = currentY / elapsed;

  if (currentY > 120 || (currentY > 40 && velocity > 0.45)) {
    closeLineBox();
  }
}

lineBox.addEventListener("touchend", finishTouch);
lineBox.addEventListener("touchcancel", finishTouch);
