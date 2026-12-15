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
  ["▦", "Tabela", () => makeTable(3, 2)],
  ["•", "Lista punktowana", "<ul><li>Wybrać zdjęcia</li><li>Zatwierdzić kolory</li><li>Wysłać pliki do drukarni</li></ul>"]
];
const examples = [
  ["Godzina", "Temat", "Osoba", "Sala"],
  ["9.00", "Projekt okładki", "Maja", "A"],
  ["11.30", "Przegląd zdjęć", "Adam", "B"],
  ["14.00", "Odbiór wydruków", "Ewa", "C"],
  ["16.00", "Podsumowanie", "Jan", "A"]
];
function addCell(row, i, j) {
  const cell = document.createElement(i ? "td" : "th");
  cell.textContent = examples[i]?.[j] ?? (i ? "" : String(j + 1));
  row.append(cell);
  return cell;
}
function makeTable(rows, cols) {
  const table = document.createElement("table");
  for (let i = 0; i < rows; ++i) {
    const row = table.insertRow();
    for (let j = 0; j < cols; ++j) addCell(row, i, j);
  }
  output.replaceChildren(table);
}
const tableCommands = [
  ["↓", "Wiersz poniżej", table => {
    const width = table.rows[0].cells.length;
    const row = table.insertRow();
    for (let j = 0; j < width; ++j) addCell(row, row.rowIndex, j);
    row.className = "inserted";
    output.scrollTop = output.scrollHeight;
  }],
  ["→", "Kolumna po prawej", table => {
    [...table.rows].forEach((row, i) => {
      addCell(row, i, row.cells.length).className = "inserted";
    });
    output.scrollLeft = output.scrollWidth;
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
  const action = filtered[index][2];
  reset.hidden = false;
  if (actions === tableCommands) {
    action(output.querySelector("table"));
  } else {
    if (typeof action === "function") action();
    else output.innerHTML = action; // Static heading and list examples only.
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
    ? "Wpisz „wiersz” albo „kolumna”." : "Wypróbuj /tab 4x3, /lista albo /nagl.";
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
  const size = /^(?:tab|tabela|table)\s+(\d+)\s*[x×*]\s*(\d+)$/.exec(value);
  if (actions === commands && size) {
    const rows = Number(size[1]), cols = Number(size[2]);
    if (rows >= 1 && rows <= 30 && cols >= 1 && cols <= 12)
      filtered = [["▦", "Tabela  " + rows + " × " + cols, () => makeTable(rows, cols)]];
  }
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
