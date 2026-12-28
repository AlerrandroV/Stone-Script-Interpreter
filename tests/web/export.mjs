// Opens a game page made from tests/audio/exportar.ss in Chromium: the file
// that the script exports is downloaded, whole and with its name.
// Usage: node export.mjs page.html
import { chromium } from "playwright";
import { readFileSync } from "node:fs";
import { pathToFileURL } from "node:url";

// Without UTF-8 in the system, Chromium drops names with accents.
const browser = await chromium.launch({ env: { ...process.env, LC_ALL: "C.UTF-8" } });
const page = await browser.newPage();
const errors = [];
page.on("pageerror", (e) => errors.push(e.message));
page.on("console", (m) => { if (["error", "warning"].includes(m.type())) errors.push(m.text()); });
const [download] = await Promise.all([
  page.waitForEvent("download", { timeout: 20000 }),
  page.goto(pathToFileURL(process.argv[2]).href),
]);
const bytes = readFileSync(await download.path());
if (download.suggestedFilename() !== "minha música.wav") errors.push("name: " + download.suggestedFilename());
if (bytes.toString("latin1", 0, 4) !== "RIFF" || !bytes.includes(Buffer.from([100, 97, 116, 97, 3, 0, 0, 0, 5, 6, 7]))) {
  errors.push("not the sound: " + bytes.toString("hex"));
}
await browser.close();
if (errors.length) {
  console.log(errors.join("\n"));
  process.exit(1);
}
console.log("the page exports the sound");
