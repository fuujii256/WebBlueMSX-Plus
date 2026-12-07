// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
// Headless test hooks (Node only, --pre-js).
//
// WEBMSX_TEST_ROM=<host path>: write the file into MEMFS 5s after
// startup and queue it via webInsertMedia(), exercising the same
// path the browser shell's drag & drop uses. Watch the frame
// checksum (WEBMSX_DEBUG=1) change after insertion.
//
// WEBMSX_DUMP=<host path>: the C side overwrites /frame-dump.ppm in
// MEMFS at each debug frame log point (needs WEBMSX_DEBUG=1 too);
// copy it out to the host path periodically so the final presented
// frame can be inspected after the run.
Module['onRuntimeInitialized'] = function () {
  var env = (typeof process !== 'undefined' && process.env)
    ? process.env : {};
  var fs = require('fs');

  if (env.WEBMSX_TEST_ROM) {
    var romPath = env.WEBMSX_TEST_ROM;
    setTimeout(function () {
      var data = fs.readFileSync(romPath);
      var name = '/media/' + romPath.split('/').pop();
      try { Module.FS.mkdir('/media'); } catch (e) {}
      Module.FS.writeFile(name, data);
      console.error('harness: inserting ' + name);
      Module.ccall('webInsertMedia', 'void', ['string'], [name]);
    }, 5000);
  }

  if (env.WEBMSX_DUMP) {
    var dumpPath = env.WEBMSX_DUMP;
    setInterval(function () {
      try {
        var data = Module.FS.readFile('/frame-dump.ppm');
        fs.writeFileSync(dumpPath, data);
      } catch (e) { /* not written yet */ }
    }, 1000);
  }
};
