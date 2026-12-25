// Opens a game page made from tests/audio/laco.ss in Chromium and checks its
// sound: nothing before a click, sound after it, and silence while the page
// is hidden. Usage: node sound.mjs page.html
import { chromium } from "playwright";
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

await page.goto(pathToFileURL(process.argv[2]).href);
await page.waitForTimeout(1500);
await expect("no sound before a click", (s) => s === "", states);
await page.mouse.click(400, 300);
await expect("running after the click", (s) => s === "running", states);
await expect("the game is heard", (v) => v > 0.05, () => page.evaluate(() => loudness()));
await page.waitForTimeout(1000);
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
