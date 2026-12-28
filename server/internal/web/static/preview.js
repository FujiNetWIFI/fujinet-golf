// The editor's preview in a window of its own. The editor owns the picture
// and the menus (editor.js, "the preview's own window"); this page only
// hands itself over, so reloading it connects it again. On a phone the
// editor shows this page over itself instead.
"use strict";

const over = window.parent !== window;
let joined = false;
try { joined = (over ? window.parent : window.opener).adoptPreview(window); } catch (e) { /* not the editor's */ }
if (joined) zoomPicture(document.getElementById("screen"), document.getElementById("preview"), false);
if (joined && !over) {
  window.addEventListener("resize", () => {
    try { localStorage.setItem("fujinet-golf-preview", JSON.stringify([innerWidth, innerHeight])); } catch (e) { /* full or off */ }
  });
} else if (!joined) {
  document.querySelector(".bar").hidden = true;
  document.getElementById("preview").hidden = true;
  document.getElementById("alone").hidden = false;
}
