// Opens a game page made from tests/image/quadrados.ss in Chromium: the dots
// of a picture fill their place, and those of a text stay round.
// Usage: node image.mjs page.html
import { chromium } from "playwright";
import { pathToFileURL } from "node:url";

const browser = await chromium.launch();
const page = await browser.newPage();
const errors = [];
page.on("pageerror", (e) => errors.push(e.message));
await page.goto(pathToFileURL(process.argv[2]).href);
const look = () => page.evaluate(() => {
  const canvas = document.querySelector("canvas");
  if (!canvas || canvas.width !== 80 || canvas.height !== 80) return `canvas ${canvas?.width}x${canvas?.height}`;
  const p = canvas.getContext("2d").getImageData(0, 0, 80, 32).data;
  const red = [255, 0, 0], blue = [0, 0, 255], black = [0, 0, 0];
  let text = 0;
  for (let y = 0; y < 32; y++) {
    for (let x = 0; x < 80; x++) {
      const c = p.slice((y * 80 + x) * 4, (y * 80 + x) * 4 + 3);
      if (y >= 16) { text += c[0] === 255 && c[1] === 0; continue; }
      const want = x < 8 ? (y < 8 ? red : blue) : x < 12 && y < 4 ? red : black;
      if (want.some((v, i) => v !== c[i])) return `at ${x},${y}: ${c}, not ${want}`;
    }
  }
  return text > 0 && text < 40 ? "" : `${text} red pixels in the text`;
});
let wrong = "nothing";
for (let i = 0; i < 40 && wrong; i++) {
  await page.waitForTimeout(250);
  wrong = await look();
}
await browser.close();
if (wrong) errors.push(wrong);
if (errors.length) {
  console.log(errors.join("\n"));
  process.exit(1);
}
console.log("the page draws the picture");
