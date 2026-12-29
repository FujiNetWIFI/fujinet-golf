// The editor's preview in a window of its own. The editor owns the picture
// and the menus (editor.js, "the preview's own window"); this page only
// hands itself over, so reloading it connects it again. On a phone the
// editor shows this page over itself instead.
"use strict";

const over = window.parent !== window;
let joined = false;
let picture = null;
const editor = over ? window.parent : window.opener;
try { joined = editor.adoptPreview(window); } catch (e) { /* not the editor's */ }
if (joined) picture = zoomPicture(document.getElementById("screen"), document.getElementById("preview"), false, editor.theCamera());
// editor.js calls this when what is shown changes: there may be a camera to move, or not
function refreshView() { if (picture) picture.hold(); }
if (joined && !over) {
  window.addEventListener("resize", () => {
    try { localStorage.setItem("fujinet-golf-preview", JSON.stringify([innerWidth, innerHeight])); } catch (e) { /* full or off */ }
  });
} else if (!joined) {
  document.querySelector(".bar").hidden = true;
  document.getElementById("preview").hidden = true;
  document.getElementById("alone").hidden = false;
}
