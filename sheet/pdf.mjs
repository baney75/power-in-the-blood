// Makes the pages to print: node sheet/pdf.mjs ONE.pbm TWO-1.pbm TWO-2.pbm FOLDER BIG-1.pbm ...
import { readFileSync, writeFileSync } from "node:fs";
import { deflateSync } from "node:zlib";
export const pdf = new Function(readFileSync(new URL("../web/page/paper.js", import.meta.url), "utf8") + "; return pdf;")();
export const picture = name => {
  const b = readFileSync(name), [, w, h] = b.subarray(0, 30).toString("latin1").match(/^P4\n(\d+) (\d+)\n/), start = `P4\n${w} ${h}\n`.length;
  return { width: +w, height: +h, bits: new Uint8Array(b.subarray(start)) };
};
if (process.argv[1].endsWith("pdf.mjs")) {
  const [one, front, back, folder, ...big] = process.argv.slice(2);
  const squeeze = b => new Uint8Array(deflateSync(b, { level: 9 }));
  for (const paper of ["letter", "a4"]) for (const [name, pages, red] of [["", [one], false], ["red-cross-", [one], true], ["two-sides-", [front, back], false], ["big-dots-", big, false]])
    writeFileSync(`${folder}/the-whole-bible-${name}${paper}.pdf`, pdf(pages.map(picture), { paper, red, squeeze }));
}
