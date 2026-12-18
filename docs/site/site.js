"use strict";

const get = (selector) => document.querySelector(selector);
const menu = get("#menu");
const nav = get("#nav");

function setMenu(open) {
  menu.setAttribute("aria-expanded", String(open));
  nav.classList.toggle("open", open);
}

menu.addEventListener("click", () => setMenu(!nav.classList.contains("open")));
document.addEventListener("click", (event) => {
  if (!menu.contains(event.target)) setMenu(false);
});
document.addEventListener("keydown", (event) => {
  if (event.key === "Escape" && nav.classList.contains("open")) {
    setMenu(false);
    menu.focus();
  }
});

// All pictures remain ordinary image links without JavaScript.
const slides = Array.from(document.querySelectorAll(".gallery a"));
const viewer = get("#viewer");
let current = 0;

function showSlide(index) {
  current = (index + slides.length) % slides.length;
  const slide = slides[current];
  get("#zoom").href = slide.href;
  for (const img of [get("#scene"), get("#full")]) {
    img.src = slide.href;
    img.alt = slide.querySelector("img").alt;
  }
  const caption = slide.querySelector("span").textContent;
  get("#caption").textContent = get("#full-caption").textContent = caption;
}

function enlarge(event, index) {
  if (!viewer.showModal || event.ctrlKey || event.metaKey || event.shiftKey) return;
  event.preventDefault();
  showSlide(index);
  viewer.showModal();
}

slides.forEach((slide, index) => {
  slide.querySelector("span").append(get("#zoom svg").cloneNode(true));
  slide.addEventListener("click", (event) => enlarge(event, index));
});
get("#zoom").addEventListener("click", (event) => enlarge(event, current));
get("#close").addEventListener("click", () => viewer.close());
viewer.addEventListener("click", (event) => {
  if (event.target === viewer) viewer.close();
});
document.querySelectorAll("[data-step]").forEach((button) => {
  button.addEventListener("click", () => showSlide(current + Number(button.dataset.step)));
});
for (const frame of [viewer, get(".monitor")]) {
  frame.addEventListener("keydown", (event) => {
    if (event.key === "ArrowLeft") showSlide(current - 1);
    if (event.key === "ArrowRight") showSlide(current + 1);
  });
  let start;
  frame.addEventListener("touchstart", (event) => { start = event.touches[0]; }, { passive: true });
  frame.addEventListener("touchend", (event) => {
    const end = event.changedTouches[0];
    const dist = end.clientX - start.clientX;
    if (Math.abs(dist) > 50 && Math.abs(dist) > Math.abs(end.clientY - start.clientY)) {
      showSlide(current + (dist < 0 ? 1 : -1));
    }
  });
}

const switches = Array.from(document.querySelectorAll("[data-input]"));
function selectControls(selected) {
  switches.forEach((button, index) => {
    button.setAttribute("aria-pressed", String(button === selected));
    for (const row of get("#controls table").rows) row.cells[index + 1].hidden = button !== selected;
  });
}
switches.forEach((button) => button.addEventListener("click", () => selectControls(button)));
selectControls(matchMedia("(pointer: coarse)").matches ? switches[2] : switches[0]);
get(".switches").hidden = false;
get("#controls thead").hidden = true;
document.documentElement.classList.add("js");
