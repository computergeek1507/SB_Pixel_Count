// Turns xLights .xmodel files plus a prebuilt SB Pixel Count .uf2 into a .uf2
// with those models in it. Everything runs in the browser.
//
// parseXModel() gives the same result as Firmware/tools/xmodel2header.py, and
// buildModelSet() writes the layout described in FlashModels.h.
"use strict";

const Builder = (() => {
  const PIXEL_COUNT = 801;            // keep in step with SB_Pixel_Count.ino
  const NO_PIXEL = 0xFFFF;
  const MAGIC = "SBPXMDL1";
  const FLASH_START = 0x10000000;
  const MODELS_ADDR = 0x10100000;     // FLASH_MODELS_ADDR
  const MODELS_MAX = 0xFF000;         // FLASH_MODELS_MAX
  const HEADER_SIZE = 20;
  const ENTRY_SIZE = 44;
  const NAME_MAX = 31;

  const UF2_BLOCK = 512;
  const UF2_PAGE = 256;
  const PAGES_PER_SECTOR = 16;        // 4 KB flash sectors
  const UF2_MAGIC = [0x0A324655, 0x9E5D5157, 0x0AB16F30];
  const UF2_HAS_FAMILY = 0x2000;
  const RP2040_FAMILY = 0xE48BFF56;

  const toInt = text => {
    if (!/^\s*[+-]?\d+\s*$/.test(text)) throw new Error("The grid data is damaged.");
    return parseInt(text, 10);
  };

  // [node, row, column, layer] for every used cell in the grid.
  function parseCells(el) {
    const cells = [];
    const compressed = el.getAttribute("CustomModelCompressed");
    if (compressed) {
      for (const entry of compressed.split(";")) {
        const parts = entry.split(",");
        if (parts.length === 3 || parts.length === 4) {
          const [node, row, col, layer = 0] = parts.map(toInt);
          cells.push([node, row, col, layer]);
        }
      }
      return cells;
    }
    (el.getAttribute("CustomModel") || "").split("|").forEach((grid, layer) =>
      grid.split(";").forEach((line, row) =>
        line.split(",").forEach((cell, col) => {
          if (cell.trim()) cells.push([toInt(cell), row, col, layer]);
        })));
    return cells;
  }

  function cleanName(name) {
    return name.replace(/[^ -~]/g, "?").slice(0, NAME_MAX);
  }

  function convert(el, fallbackName) {
    const cells = parseCells(el).filter(c => c[0] > 0);
    if (!cells.length) throw new Error("The model has no nodes in its grid.");

    let left = Infinity, top = Infinity, right = 0, bottom = 0, count = 0;
    for (const [node, row, col] of cells) {
      left = Math.min(left, col); right = Math.max(right, col);
      top = Math.min(top, row); bottom = Math.max(bottom, row);
      count = Math.max(count, node);
    }
    const width = right - left + 1, height = bottom - top + 1;
    if (Math.max(width, height, count) >= NO_PIXEL) throw new Error("The model is too large.");

    const points = new Array(count).fill(null);
    let used = 0;
    for (const [node, row, col] of cells) {
      // A node drawn in several cells is one pixel: use its first cell.
      if (!points[node - 1]) { points[node - 1] = [col - left, row - top]; used++; }
    }

    const warnings = [];
    if (cells.some(c => c[3])) warnings.push("3D model: the layers are flattened to a front view.");
    const strings = parseInt(el.getAttribute("CustomStrings") || "1", 10);
    if (strings > 1) warnings.push(`${strings} strings: the test treats them as one continuous string.`);
    if (count > PIXEL_COUNT) warnings.push(`${count} nodes: only the first ${PIXEL_COUNT} will light.`);
    if (used < count) warnings.push(`${count - used} node numbers are missing from the grid and stay off.`);

    return {name: cleanName(el.getAttribute("name") || fallbackName), width, height, points, warnings};
  }

  // Every custom model in the file. Throws an Error with a readable message.
  function parseXModel(text, fileName) {
    const xml = new DOMParser().parseFromString(text, "application/xml");
    if (xml.getElementsByTagName("parsererror").length) {
      throw new Error("This isn't a readable .xmodel file.");
    }
    // Older exports: <custommodel>. Newer: <models><model DisplayAs="Custom">.
    const found = [...xml.getElementsByTagName("*")].filter(e =>
      e.tagName === "custommodel" ||
      (e.tagName === "model" && e.getAttribute("DisplayAs") === "Custom"));
    if (!found.length) {
      throw new Error("No custom model found. For a matrix, tree, etc. use “Export as Custom xLights Model” in xLights.");
    }
    return found.map(e => convert(e, fileName.replace(/(\.xmodel)?(\.txt|\.xml)?$/i, "")));
  }

  function crc32(bytes) {
    let crc = 0xFFFFFFFF;
    for (const b of bytes) {
      crc ^= b;
      for (let i = 0; i < 8; i++) crc = (crc >>> 1) ^ ((crc & 1) ? 0xEDB88320 : 0);
    }
    return ~crc >>> 0;
  }

  function buildModelSet(models) {
    const nodes = models.reduce((sum, m) => sum + m.points.length, 0);
    const size = HEADER_SIZE + models.length * ENTRY_SIZE + nodes * 4;
    if (size > MODELS_MAX) throw new Error("These models don't fit on the board. Remove a few.");

    const out = new Uint8Array(size);
    const view = new DataView(out.buffer);
    const putText = (at, text) => { for (let i = 0; i < text.length; i++) out[at + i] = text.charCodeAt(i); };
    putText(0, MAGIC);
    view.setUint32(8, size, true);
    view.setUint32(16, models.length, true);
    let data = HEADER_SIZE + models.length * ENTRY_SIZE;
    models.forEach((m, i) => {
      const at = HEADER_SIZE + i * ENTRY_SIZE;
      putText(at, cleanName(m.name));
      view.setUint16(at + 32, m.points.length, true);
      view.setUint16(at + 34, m.width, true);
      view.setUint16(at + 36, m.height, true);
      view.setUint32(at + 40, data, true);
      for (const p of m.points) {
        view.setUint16(data, p ? p[0] : NO_PIXEL, true);
        view.setUint16(data + 2, p ? p[1] : NO_PIXEL, true);
        data += 4;
      }
    });
    view.setUint32(12, crc32(out.subarray(16)), true);
    return out;
  }

  // Flash image, starting at FLASH_START, held in a .uf2.
  function readUf2(uf2) {
    const bad = () => new Error("The firmware file is damaged.");
    if (!uf2.length || uf2.length % UF2_BLOCK) throw bad();
    const view = new DataView(uf2.buffer, uf2.byteOffset, uf2.length);
    const image = new Uint8Array(uf2.length / UF2_BLOCK * UF2_PAGE);
    for (let at = 0, n = 0; at < uf2.length; at += UF2_BLOCK, n++) {
      const word = i => view.getUint32(at + i * 4, true);
      if (word(0) !== UF2_MAGIC[0] || word(1) !== UF2_MAGIC[1] || word(127) !== UF2_MAGIC[2] ||
          word(3) !== FLASH_START + n * UF2_PAGE || word(4) !== UF2_PAGE ||
          word(5) !== n || word(7) !== RP2040_FAMILY) throw bad();
      image.set(uf2.subarray(at + 32, at + 32 + UF2_PAGE), n * UF2_PAGE);
    }
    return image;
  }

  // The RP2040 boot ROM works out which 4 KB sector to erase from the block
  // number, so every sector in the file has to be complete.
  function writeUf2(parts) {
    const pages = [];
    for (const {addr, bytes} of parts) {
      const count = Math.ceil(bytes.length / UF2_PAGE / PAGES_PER_SECTOR) * PAGES_PER_SECTOR;
      for (let i = 0; i < count; i++) {
        const page = new Uint8Array(UF2_PAGE).fill(0xFF);
        page.set(bytes.subarray(i * UF2_PAGE, (i + 1) * UF2_PAGE));
        pages.push([addr + i * UF2_PAGE, page]);
      }
    }
    const out = new Uint8Array(pages.length * UF2_BLOCK);
    const view = new DataView(out.buffer);
    pages.forEach(([addr, page], n) => {
      const at = n * UF2_BLOCK;
      [UF2_MAGIC[0], UF2_MAGIC[1], UF2_HAS_FAMILY, addr, UF2_PAGE, n, pages.length, RP2040_FAMILY]
        .forEach((word, i) => view.setUint32(at + i * 4, word, true));
      out.set(page, at + 32);
      view.setUint32(at + UF2_BLOCK - 4, UF2_MAGIC[2], true);
    });
    return out;
  }

  function contains(bytes, text) {
    const codes = [...text].map(c => c.charCodeAt(0));
    for (let i = bytes.indexOf(codes[0]); i >= 0; i = bytes.indexOf(codes[0], i + 1)) {
      if (codes.every((c, k) => bytes[i + k] === c)) return true;
    }
    return false;
  }

  function buildFirmware(baseUf2, models) {
    const image = readUf2(baseUf2);
    if (!contains(image, MAGIC)) throw new Error("The firmware on this site is too old to hold uploaded models.");
    if (image.length > MODELS_ADDR - FLASH_START) throw new Error("The firmware is too large.");
    return writeUf2([
      {addr: FLASH_START, bytes: image},
      {addr: MODELS_ADDR, bytes: buildModelSet(models)},
    ]);
  }

  // Color of a point in the board's test pattern: 0 red, 1 green, 2 blue.
  function barColor(model, point, axis) {
    const size = axis === 0 ? model.width : model.height;
    return Math.floor(point[axis] * Math.min(size, 6) / size) % 3;
  }

  return {parseXModel, buildFirmware, barColor, NAME_MAX, PIXEL_COUNT};
})();
