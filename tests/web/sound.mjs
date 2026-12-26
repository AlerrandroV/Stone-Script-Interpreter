// Opens a game page made from tests/audio/laco.ss in Chromium and checks its
// sound: nothing before a click, sound after it, and silence while the page
// is hidden. Usage: node sound.mjs page.html
import { chromium } from "playwright";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { pathToFileURL } from "node:url";

const browser = await chromium.launch({ args: ["--autoplay-policy=user-gesture-required"] });
const page = await browser.newPage({ viewport: { width: 960, height: 600 } });
const errors = [];
page.on("pageerror", (e) => errors.push(e.message));
page.on("console", (m) => { if (m.type() === "error" || m.type() === "warning") errors.push(m.text()); });
// What reaches the speakers also reaches an analyser.
await page.addInitScript(() => {
  window.contexts = [];
  const Real = window.AudioContext;
  window.AudioContext = class extends Real {
    constructor(...args) {
      super(...args);
      this.probe = this.createAnalyser();
      contexts.push(this);
    }
  };
  const connect = AudioNode.prototype.connect;
  AudioNode.prototype.connect = function (to, ...rest) {
    if (to === this.context.destination) connect.call(this, this.context.probe);
    return connect.call(this, to, ...rest);
  };
  window.loudness = () => {
    const samples = new Float32Array(2048);
    contexts[0].probe.getFloatTimeDomainData(samples);
    return Math.max(...samples.map(Math.abs));
  };
  window.hide = (hidden) => {
    Object.defineProperty(document, "hidden", { value: hidden, configurable: true });
    document.dispatchEvent(new Event("visibilitychange"));
  };
});
const states = () => page.evaluate(() => contexts.map((c) => c.state).join());
async function expect(what, wanted, get) {
  let got;
  for (let i = 0; i < 40; i++) {
    got = await get();
    if (wanted(got)) return console.log("ok:", what);
    await page.waitForTimeout(100);
  }
  errors.push(`${what}: got ${got}`);
}

// The first mix also makes the memory grow, which moves it: the page must cope.
const grown = join(mkdtempSync(join(tmpdir(), "mindstone-")), "page.html");
const html = readFileSync(process.argv[2], "utf8");
const made = "M = await createMindstone();";
if (!html.includes(made)) throw new Error("the page changed: " + made);
writeFileSync(grown, html.replace(made, () => made + `
  const mix = M._ms_mix;
  M._ms_mix = (n) => { const at = mix(n); if (!window.grew) window.grew = M._malloc(96 << 20); return at; };`));
await page.goto(pathToFileURL(grown).href);
await page.waitForTimeout(1500);
await expect("no sound before a click", (s) => s === "", states);
await page.mouse.click(400, 300);
await expect("running after the click", (s) => s === "running", states);
await expect("the game is heard", (v) => v > 0.05, () => page.evaluate(() => loudness()));
await page.waitForTimeout(1000);
await expect("after the memory grew", (v) => v > 0, () => page.evaluate(() => window.grew || 0));
await expect("and goes on", (v) => v > 0.05, () => page.evaluate(() => loudness()));
await page.evaluate(() => hide(true));
await expect("suspended when hidden", (s) => s === "suspended", states);
await page.evaluate(() => hide(false));
await expect("back with the page", (s) => s === "running", states);
await browser.close();
if (errors.length) {
  console.log("errors:\n" + errors.join("\n"));
  process.exit(1);
}
console.log("the web game sounds");
