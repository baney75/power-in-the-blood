// Same artwork in a browser and at build time.
export function drawBack(square, cells, edition = "en", mask) {
  const bits = (rows, w) => { const step = (w + 7) >> 3, out = new Uint8Array(step * rows.length); rows.forEach((r, y) => r.forEach((on, x) => { if (on) out[y * step + (x >> 3)] |= 128 >> (x & 7); })); return out; };
  return ({ add, n, pw, ph, squeeze }) => {
  const W = pw * .24, H = ph * .24, dot = .54, one = 1.44; // points: the starter's squares are 1/50 inch, the big dots 1/133
  const images = [], draw = [], put = (rows, w, size, x, y) => {
    const i = images.length, at = add(`<</Type/XObject/Subtype/Image/Width ${w}/Height ${rows.length}/ImageMask true/BitsPerComponent 1/Decode[1 0]/Interpolate false${squeeze ? "/Filter/FlateDecode" : ""}>>`, squeeze ? squeeze(bits(rows, w)) : bits(rows, w));
    images.push(`/D${i} ${at} 0 R`); draw.push(`q 0 g ${n(w * size)} 0 0 ${n(rows.length * size)} ${n(x)} ${n(y)} cm /D${i} Do Q`);
  };
  const wide = cells.width * dot, tall = cells.height * dot, side = 177 * one, left = (W - wide) / 2, top = H - (H - tall - side - 18) / 2;
  put(square, 177, one, left, top - side); put(cells.rows, cells.width, dot, left, top - side - 18 - tall);
  const x = left + side + 20, line = (font, size, y, words) => draw.push(`BT /${font} ${size} Tf ${n(x)} ${n(top - y)} Td (${words.replace(/[()\\]/g, "\\$&")}) Tj ET`);
  if (mask) {
    line("F1", 17, 15, "Bible / " + edition);
    const bytes = Uint8Array.from(atob(mask), c => c.charCodeAt(0));
    const at = add("<</Type/XObject/Subtype/Image/Width 568/Height 444/ImageMask true/BitsPerComponent 1/Decode[1 0]/Interpolate false/Filter/FlateDecode>>", bytes);
    images.push(`/Guide ${at} 0 R`);
    draw.push(`q 0 g 284 0 0 222 ${n(x)} ${n(top - 249)} cm /Guide Do Q`);
    return { draw: draw.join("\n"), images: images.join(" ") };
  }
  line("F1", 17, 15, "Offline Bible / " + edition + " / Start here");
  let y = 39;
  for (const [head, ...lines] of [
    ["1. Copy the large QR code on the left.", "Scan with your camera and copy the full text.", "It starts with data:text/html, and holds a tiny program."],
    ["iPhone: If Camera has no Copy option", "Open Shortcuts. Tap + and add these actions in order:", "Scan QR/Bar Code, then Copy to Clipboard.", "Tap Play and scan the code."],
    ["2. Paste into the address bar and tap Go.", "Use Safari on iPhone or Chrome on Android.", "If you see a search, check that you copied the full text."],
    ["3. Photograph the big dots below.", "Tap the file button. Take or choose 1 or 2 sharp photos."],
    ["4. Turn over for the Bible.", "Take 6 to 9 close, overlapping photos of the small dots.", "Tap Give to save the reader, save plain text or reprint."],
  ]) { line("F1", 11, y, head); y += 14; for (const l of lines) { line("F2", 10.5, y, l); y += 13; } y += 6; }
  return { draw: draw.join("\n"), images: images.join(" ") };
};
}
