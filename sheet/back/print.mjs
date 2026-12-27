// Same artwork in a browser and at build time.
export function drawBack(square, cells) {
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
  line("F1", 20, 15, "Offline Bible / Start here");
  let y = 37;
  for (const [head, ...lines] of [
    ["1. Scan the square code with your camera.", "Copy the full text. It contains the starter program."],
    ["2. Paste it into your browser's address bar, and go.", "On Android, use Chrome. One button appears."],
    ["3. Photograph the big dots below.", "One or two close, sharp photos. They hold the reader,", "which then opens by itself."],
    ["4. Turn the page over, and photograph the small dots.", "Six to nine close photos. They hold the whole Bible."],
    ["5. Pass it on.", "Tap Give. Save a copy or make a new two-sided sheet.", "The next reader needs no internet either."],
  ]) { line("F1", 11, y, head); y += 13; for (const l of lines) { line("F2", 10, y, l); y += 12; } y += 6; }
  for (const l of ["If your camera won't show the text (many iPhones won't),", "use a code scanner app that can copy text, or ask someone", "to send you the file."]) { line("F2", 9, y, l); y += 11; }
  return { draw: draw.join("\n"), images: images.join(" ") };
};
}
