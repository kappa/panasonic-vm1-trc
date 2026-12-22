// SPDX-License-Identifier: LGPL-2.1-or-later
// Runs the decoding part of the web page under Node: web-check.js PAGE.html IN.vm1 OUT.wav
// Exit status 0 and a WAV file, or 2 and the page's message on stderr.
const fs = require("fs");
const [page, src, dst] = process.argv.slice(2);
const html = fs.readFileSync(page, "utf8");
const core = html.split("/*core-begin*/")[1].split("/*core-end*/")[0];
const { loadCodec, vm1ToWav } = new Function(core + "; return { loadCodec, vm1ToWav };")();
loadCodec().then((codec) => {
    try {
        const r = vm1ToWav(codec, new Uint8Array(fs.readFileSync(src)));
        fs.writeFileSync(dst, r.wav);
        console.log(`${r.rate} Hz, ${r.seconds.toFixed(1)} s, ${r.limited} limited` +
                    (r.unconfirmed ? ", unconfirmed" : ""));
    } catch (e) {
        console.error(e.message);
        process.exit(2);
    }
});
