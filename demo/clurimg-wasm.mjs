/**
 * Load the WASM library. By default the binary sits beside this module.
 */
export async function createClurimg(wasmUrl = new URL("./clurimg.wasm", import.meta.url)) {
  const response = await fetch(wasmUrl);
  if (!response.ok) {
    throw new Error(`Could not load Clurimg WASM (HTTP ${response.status})`);
  }

  const { instance } = await WebAssembly.instantiate(await response.arrayBuffer());
  const { memory, __heap_base: heap, recolor_rgba: recolorRgba } = instance.exports;
  const offset = heap.value;
  const pageSize = 65536;

  return {
    /**
     * Recolor 8-bit RGBA ImageData and return { imageData, matched }.
     * The source stays available for subsequent calls.
     */
    recolor(source, { color = "#3498db", fullFill = false } = {}) {
      if (!(source.data instanceof Uint8ClampedArray)) {
        throw new TypeError("Expected 8-bit RGBA ImageData");
      }
      if (typeof color !== "string" || !/^#?(?:[0-9a-f]{3}|[0-9a-f]{6})$/i.test(color)) {
        throw new TypeError("Expected a 3- or 6-digit HEX color");
      }

      let hex = color.replace(/^#/, "");
      if (hex.length === 3) hex = hex.replace(/./g, digit => digit + digit);

      const end = offset + source.data.length;
      if (end > memory.buffer.byteLength) {
        memory.grow(Math.ceil((end - memory.buffer.byteLength) / pageSize));
      }

      const pixels = new Uint8ClampedArray(memory.buffer, offset, source.data.length);
      pixels.set(source.data);
      const matched = Boolean(recolorRgba(offset, pixels.length / 4,
                                         Number.parseInt(hex, 16), fullFill ? 1 : 0));
      const imageData = new ImageData(pixels.slice(), source.width, source.height,
                                      { colorSpace: source.colorSpace });
      return { imageData, matched };
    }
  };
}
