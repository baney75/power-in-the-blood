// Only assemble our own verified, two-page print files. Keep all original image bytes.
(() => {
  const editions = /* catalogue */ {};
  const ids = window.editionIds = Object.keys(editions);
  window.readerInfo = id => {
    if (!ids.includes(id)) throw Error("Unknown edition");
    return editions[id].reader;
  };
  window.readerBytes = async id => {
    const [url,integrity,size] = id==="terminal" ? editions.en.terminal : readerInfo(id);
    if (!("integrity" in Request.prototype)) throw Error("Verification unavailable");
    const response = await fetch(url,{integrity,redirect:"error",mode:"same-origin"});
    if (response.status !== 200) throw Error("Reader unavailable");
    const bytes = new Uint8Array(await response.arrayBuffer());
    if (bytes.length !== size) throw Error("Incomplete reader");
    return bytes;
  };
  const encode = new TextEncoder(), decode = new TextDecoder();
  window.printEditions = async (chosen, paper) => {
    if (!["a4","letter"].includes(paper) || !chosen.length || chosen.length > 5 ||
        chosen.some(id => !ids.includes(id)) || new Set(chosen).size !== chosen.length) throw Error("Invalid selection");
    const objects = [null, null], kids = [];
    for (const id of chosen) {
      const [url, integrity, offsets] = editions[id][paper];
      const response = await fetch(url, {integrity, redirect:"error"});
      if (response.status !== 200) throw Error("Sheet unavailable");
      const bytes = new Uint8Array(await response.arrayBuffer());
      const object = i => bytes.subarray(offsets[i] + String(i).length + 7, offsets[i+1] - 8);
      if (objects.length === 2) {
        objects[0] = object(1);
        objects.push(object(3), object(4));
      }
      const shift = objects.length - 4;
      for (let i = 5; i <= offsets.length - 2; ++i) {
        if (i === 7 || i === offsets.length - 2) {
          const page = decode.decode(object(i)).replace(/(\d+) 0 R/g, (ref, n) => +n > 4 ? (+n + shift) + " 0 R" : ref);
          kids.push(objects.push(encode.encode(page)) + " 0 R");
        } else objects.push(object(i));
      }
    }
    objects[1] = encode.encode("<</Type/Pages/Count " + kids.length + "/Kids[" + kids.join(" ") + "]>>");
    const parts = [], entries = ["0000000000 65535 f "];
    let at = 0;
    function append(data) {
      const bytes = typeof data === "string" ? encode.encode(data) : data;
      parts.push(bytes);
      at += bytes.length;
    }
    append("%PDF-1.4\n");
    objects.forEach((bytes,i) => {
      entries.push(String(at).padStart(10,"0") + " 00000 n ");
      append((i+1) + " 0 obj\n"); append(bytes); append("\nendobj\n");
    });
    append("xref\n0 " + entries.length + "\n" + entries.join("\n") + "\ntrailer\n<</Size " +
      entries.length + "/Root 1 0 R>>\nstartxref\n" + at + "\n%%EOF\n");
    const a = document.createElement("a");
    a.download = "Bible-" + chosen.join("-") + "-" + paper + ".pdf";
    a.href = URL.createObjectURL(new Blob(parts, {type:"application/pdf"}));
    document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 60000);
  };
})();
