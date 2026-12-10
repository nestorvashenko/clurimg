import { createClurimg } from "./clurimg-wasm.mjs";

const fileInput = document.querySelector("#file");
const drop = document.querySelector("#drop");
const color = document.querySelector("#color");
const fill = document.querySelector("#fill");
const save = document.querySelector("#save");
const status = document.querySelector("#status");
const previews = document.querySelector("#previews");
const original = document.querySelector("#original");
const result = document.querySelector("#result");
const inputContext = original.getContext("2d", { willReadFrequently: true });
const outputContext = result.getContext("2d");

let library;
let source;
let filename;
let request = 0;

const engine = createClurimg();

engine.catch(() => {
  status.textContent = "Не удалось загрузить WASM. Откройте собранную демку через локальный HTTP-сервер.";
});

function render() {
  if (!source) return;

  const { imageData, matched } = library.recolor(source, {
    color: color.value,
    fullFill: fill.checked
  });
  outputContext.putImageData(imageData, 0, 0);
  status.textContent = matched ? filename : `${filename} · Нет пикселей для перекраски`;
  previews.hidden = false;
  save.disabled = false;
}

function renderPreview() {
  try {
    render();
  } catch {
    save.disabled = true;
    status.textContent = "Не удалось перекрасить изображение. Попробуйте файл меньшего размера.";
  }
}

async function openFile(file) {
  if (!file) return;
  const current = ++request;
  source = null;
  save.disabled = true;
  previews.hidden = true;
  status.textContent = "Загрузка изображения…";
  const url = URL.createObjectURL(file);
  try {
    library = await engine;
    const image = new Image();
    image.src = url;
    await image.decode();
    if (current !== request) return;

    original.width = result.width = image.naturalWidth;
    original.height = result.height = image.naturalHeight;
    inputContext.drawImage(image, 0, 0);
    source = inputContext.getImageData(0, 0, original.width, original.height);
    filename = file.name;
    renderPreview();
  } catch {
    if (current === request) {
      status.textContent = library ? "Браузер не смог открыть это изображение." :
        "Не удалось загрузить WASM. Откройте собранную демку через локальный HTTP-сервер.";
    }
  } finally {
    URL.revokeObjectURL(url);
  }
}

fileInput.addEventListener("change", () => {
  openFile(fileInput.files[0]);
  fileInput.value = "";
});
window.addEventListener("dragover", event => {
  if (!event.dataTransfer.types.includes("Files")) return;
  event.preventDefault();
  event.dataTransfer.dropEffect = "copy";
  drop.classList.add("active");
});
window.addEventListener("dragleave", event => {
  if (!event.relatedTarget) drop.classList.remove("active");
});
window.addEventListener("drop", event => {
  if (!event.dataTransfer.files.length) return;
  event.preventDefault();
  drop.classList.remove("active");
  openFile(event.dataTransfer.files[0]);
});
color.addEventListener("input", renderPreview);
fill.addEventListener("change", renderPreview);
save.addEventListener("click", () => {
  const name = filename.replace(/\.[^.]+$/, "") || "image";
  result.toBlob(blob => {
    if (!blob) return;
    const link = document.createElement("a");
    link.href = URL.createObjectURL(blob);
    link.download = `${name}-clurimg.png`;
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 30000);
  });
});
