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

let wasm;
let source;
let filename;
let request = 0;

const engine = (async () => {
  const response = await fetch("clurimg.wasm");
  if (!response.ok) throw new Error("WASM недоступен");
  const { instance } = await WebAssembly.instantiate(await response.arrayBuffer());
  return instance.exports;
})();

engine.catch(() => {
  status.textContent = "Не удалось загрузить WASM. Откройте собранную демку через локальный HTTP-сервер.";
});

function render() {
  if (!source) return;

  const { memory, __heap_base: heap, recolor_rgba: recolor } = wasm;
  const end = heap.value + source.data.length;
  const pageSize = 65536;
  if (end > memory.buffer.byteLength) {
    memory.grow(Math.ceil((end - memory.buffer.byteLength) / pageSize));
  }
  const pixels = new Uint8Array(memory.buffer, heap.value, source.data.length);
  pixels.set(source.data);
  const matched = recolor(heap.value, pixels.length / 4, parseInt(color.value.slice(1), 16),
                          Number(fill.checked));
  const preview = new ImageData(new Uint8ClampedArray(pixels), source.width, source.height);
  outputContext.putImageData(preview, 0, 0);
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
    wasm = await engine;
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
      status.textContent = wasm ? "Браузер не смог открыть это изображение." :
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
