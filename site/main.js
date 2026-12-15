"use strict";

const descriptions = {
  commands: "Polecenia pod ukośnikiem w edytorze tekstu",
  writer: "Dokument Plan na środę i pasek formatowania",
  sheet: "Budżet pracowni z formułą sumującą wydatki",
  pdf: "Komentarz i podświetlenie w dokumencie PDF",
  home: "Ekran startowy i przykładowe dokumenty"
};
const screenImage = document.querySelector("#screen");
const tabs = document.querySelectorAll("[data-view]");
for (const tab of tabs) {
  tab.addEventListener("click", () => {
    for (const other of tabs) other.setAttribute("aria-pressed", String(other === tab));
    screenImage.src = "images/" + tab.dataset.view + ".png";
    screenImage.alt = descriptions[tab.dataset.view];
  });
}
const viewer = document.querySelector("#zoom");
document.querySelector(".shot").addEventListener("click", () => {
  const image = viewer.querySelector("img");
  image.src = screenImage.src;
  image.alt = screenImage.alt;
  viewer.showModal();
});
viewer.addEventListener("click", () => viewer.close());

const commands = [
  ["H1", "Nagłówek 1", "<h3>Plan na środę</h3>"],
  ["▦", "Tabela", "<table><tr><th>Godzina</th><th>Temat</th></tr><tr><td>9.00</td><td>Projekt okładki</td></tr><tr><td>11.30</td><td>Przegląd zdjęć</td></tr></table>"],
  ["•", "Lista punktowana", "<ul><li>Wybrać zdjęcia</li><li>Zatwierdzić kolory</li><li>Wysłać pliki do drukarni</li></ul>"]
];
const tableCommands = [
  ["↓", "Wiersz poniżej", table => {
    const row = table.insertRow();
    row.insertCell().textContent = "14.00";
    row.insertCell().textContent = "Odbiór wydruków";
    row.className = "inserted";
  }],
  ["→", "Kolumna po prawej", table => {
    const names = ["Osoba", "Maja", "Adam"];
    [...table.rows].forEach((row, i) => {
      const cell = document.createElement(i ? "td" : "th");
      cell.textContent = names[i];
      cell.className = "inserted";
      row.append(cell);
    });
  }]
];
const input = document.querySelector("#command");
const promptText = input.placeholder;
const results = document.querySelector(".results");
const output = document.querySelector("#output");
const reset = document.querySelector(".reset");
const canonical = text => text.toLowerCase().replace(/ł/g,"l").normalize("NFD").replace(/[\u0300-\u036f]/g,"");
let actions = commands;
let filtered = actions;
let current = 0;
function choose(index) {
  if (!filtered[index]) return;
  // All examples are static snippets. Typed text is used only to filter them.
  const action = filtered[index][2];
  reset.hidden = false;
  if (actions === tableCommands) {
    action(output.querySelector("table"));
  } else {
    output.innerHTML = action;
    if (output.querySelector("table")) {
      actions = tableCommands;
      input.placeholder = "Wpisz wiersz lub kolumna";
      input.value = "";
      filter();
      input.focus();
      return;
    }
  }
  results.hidden = true;
  input.parentElement.hidden = true;
  reset.focus();
}
function render() {
  results.replaceChildren();
  if (!filtered.length) results.textContent = actions === tableCommands
    ? "Wpisz „wiersz” albo „kolumna”." : "Wpisz „tabela”, „lista” albo „nagłówek”.";
  filtered.forEach(([icon, label], index) => {
    const row = document.createElement("button");
    row.type = "button";
    row.className = index === current ? "result active" : "result";
    const mark = document.createElement("span");
    mark.textContent = icon;
    mark.setAttribute("aria-hidden", "true");
    const name = document.createElement("span");
    name.textContent = label;
    row.append(mark, name);
    if (index === current) {
      const shortcut = document.createElement("small");
      shortcut.textContent = "Enter ↵";
      row.append(shortcut);
    }
    row.addEventListener("click", () => choose(index));
    results.append(row);
  });
}
function filter() {
  const value = canonical(input.value.replace(/^\//, "").trim());
  filtered = actions.filter(([icon, label]) => canonical(icon + " " + label).includes(value));
  current = 0;
  render();
}
input.addEventListener("input", filter);
input.addEventListener("keydown", event => {
  if (event.key === "Escape") {
    input.value = "";
    filter();
  } else if (event.key === "Enter") {
    choose(current);
  } else if (filtered.length && ["ArrowUp", "ArrowDown"].includes(event.key)) {
    event.preventDefault();
    current = (current + (event.key === "ArrowUp" ? -1 : 1) + filtered.length) % filtered.length;
    render();
  }
});
reset.addEventListener("click", () => {
  actions = commands;
  input.placeholder = promptText;
  output.replaceChildren();
  input.value = "";
  reset.hidden = true;
  results.hidden = false;
  input.parentElement.hidden = false;
  filter();
  input.focus();
});
render();
