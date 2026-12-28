// The editor's preview in a window of its own. The editor owns the picture
// and the menus (editor.js, "the preview's own window"); this page only
// hands itself over, so reloading it connects it again.
"use strict";

let joined = false;
try { joined = !!window.opener && window.opener.adoptPreview(window); } catch (e) { /* not the editor's */ }
if (joined) {
  window.addEventListener("resize", () => {
    try { localStorage.setItem("fujinet-golf-preview", JSON.stringify([innerWidth, innerHeight])); } catch (e) { /* full or off */ }
  });
} else {
  document.querySelector(".bar").hidden = true;
  document.getElementById("preview").hidden = true;
  document.getElementById("alone").hidden = false;
}
