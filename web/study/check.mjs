import {readFileSync} from "node:fs";
import assert from "node:assert/strict";
const source = readFileSync("web/study.js","utf8");
const links = readFileSync("web/study/links.txt","ascii").trimEnd();
const {textAt,number,related} = Function("links",
  source.slice(source.indexOf("function number("),source.indexOf("let current,")) +
  "return {textAt,number,related}")(links);
const data=["s1\tTitle\np\t\x05First\x01footnote\x02\x06\x05\x03Third\x04\nq1\tcontinued"];
assert.deepEqual([1,2,3,4].map(v=>textAt(data,0,v)),["First","","Third continued",""]);
assert.equal(number(0),0);
assert.equal(links.length,(1190+number(1189))*3);
for(let i=0;i<1189;i++) assert(number(i)<number(i+1));
let total=0;
for(let i=0;i<number(1189);i++) {
  const to=number(1190+i);
  if(!to || to===32767) continue;
  assert(to<=number(1189) && to!==i+1 && number(1190+to-1)!==32767);
  total++;
}
assert.equal(total,29320);
assert.deepEqual(related(0,number(1)+1),[]);
console.log("Passed omissions and",total,"cross-references");
