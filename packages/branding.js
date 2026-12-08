// SwitchRoo branding for the device's own web page: a MakerRoo header bar
// with the logo (to makerroo.com.au) and links to the docs, the source and
// the firmware files. web_server serves this as /0.js and the page runs
// it after its own script, so it only adds to the page; ESPHome's controls
// are untouched. The logo is MakerRoo's, inline so it needs no internet.
// The names SwitchRoo and MakerRoo and the logo aren't licensed with this
// code (README).
(() => {
  const site = "https://makerroo.com.au/";
  const docs = "https://docs.makerroo.com.au";
  const github = "https://github.com/MakerRoo";
  const logo = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 237 111.2' fill='none' stroke='#fff'><g transform='matrix(0.5554,0,0,0.5591,42.4945,-32.3069)'><path d='M 297.2,211.8 H 251.7 l -19.7,-19.7 h -97.5' stroke-width='1.76'/><path d='M 313.6,235.9 H 238 L 224.9,222.6 V 206 H 134.5' stroke-width='1.76' stroke-linejoin='round'/><path d='m 195,244.1 -11.4,-11.4 h -49.1' stroke-width='1.76' stroke-linejoin='round'/><path d='M 339.5,253 H 230.5 l -32.8,-32.8 h -63.2' stroke-width='1.76'/><path d='m 254.3,192 h 24 l 13.9,-13.8 27.4,-0' stroke-width='1.76'/><circle cx='251' cy='192.2' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='323' cy='178.2' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='300.6' cy='211.7' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='131' cy='192.1' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='317.1' cy='235.9' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='131' cy='205.9' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='131' cy='220.1' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='131' cy='232.7' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='343' cy='253' r='2.73' stroke-width='1.76' stroke-linejoin='round'/><circle cx='197.4' cy='246.6' r='2.73' stroke-width='1.76' stroke-linejoin='round'/></g><g transform='matrix(0.5554,0,0,0.5591,-7.3228,-21.3026)'><path d='m 53,209.9 c -0.5,0 -1,-0.1 -1.5,-0.2 -2.7,-0.6 -4.4,-2.7 -4.3,-5.4 0.2,-4.4 9.6,-17.3 12.4,-21.2 5.6,-6.3 9.5,-15.5 17.8,-17.3 5.3,-11.7 10.9,-23.8 18.8,-30 9.9,-7.7 12.3,-23.8 14.5,-38 1.4,-9.1 2.7,-17.8 5.9,-22.9 4.2,-6.7 9,-11 14.3,-12.9 -1.1,-1.2 -2.3,-2.5 -3.7,-3.7 -4.7,-4.1 -9.6,-6.2 -14.5,-6.3 -4.9,4.2 -9.6,9.6 -14.1,16.2 -9.9,14.5 -17.9,33.2 -26.4,52.9 -4,9.4 -8.2,19 -12.6,28.5 -3,6.4 -8.2,12.1 -15.4,16.8 -6.7,4.4 -13.7,7.1 -18.4,8.5 -5.2,1.6 -10.2,2.5 -11.1,1.9 -0.6,-0.4 -0.7,-0.9 -0.7,-1.1 0.1,-1.1 1.4,-2.6 15.8,-8.3 13.6,-5.4 31.1,-33.9 38.9,-57.1 C 70.3,105.9 71.6,101.8 72.9,98 84.5,63.3 85.2,61.2 103.4,53.1 c 3,-1.3 6.3,-0.4 9.2,-0.8 l 0.2,-0 c 7.2,-6.1 14.6,-10.9 23.3,-12.4 13.7,-2.3 27.4,0.1 40.6,7.1 11.2,6 20,14 26.4,19.9 3.4,3.1 6.2,5.6 8.1,6.8 3.5,2 9.2,1.3 15.6,-1.9 5.3,-2.6 11.8,-7 14.5,-10.4 -8,-3.6 -13.4,-10.3 -14.3,-14.6 -0.6,-2.8 -0.2,-5 1.1,-5.9 1.1,-0.8 2.7,-0.6 4.8,0.6 4.5,2.7 10.7,10.3 9.9,16.1 -0.1,1.1 -0.6,2.4 -1.5,3.7 0.9,0.4 1.9,0.6 2.9,0.9 15.2,3.5 17.6,5.7 17.3,9.5 -0.5,5.3 5.7,10.4 9.4,13.5 l 0.6,0.5 c 2.1,1.7 1.8,2.8 1.1,4 -0.2,0.4 -0.3,0.7 -0.4,1.1 -0.3,1.7 -0.9,2.9 -1.9,3.4 -1.5,0.8 -3.4,0.1 -5.9,-1 -2.9,-1.4 -10.3,-4.5 -18.1,-4 -6.4,0.4 -11.7,4.9 -14.9,7.7 -0.7,0.6 -1.4,1.2 -1.9,1.5 -0.8,0.6 -2.9,1.9 -5.5,3.7 -6.5,4.3 -17.4,11.5 -19,13.4 -2.3,2.7 -4.6,6.3 -6,10.1 0.2,0.7 0.5,2.2 0.5,2.2 2.2,10.5 4.4,24.1 -0.3,29.1 -1.6,1.6 -3.3,2.1 -4.8,1.2 -2.2,-1.3 -2.9,-4.9 -1.8,-8.3 0.5,-1.4 0.9,-3.9 1.5,-6.7 1,-5 2.8,-11.5 5,-17.5 -3.1,-12.7 -8.6,-16.2 -18.3,-19.4 -13.8,-4.5 -20.6,-3 -23.9,-0.9 -2.3,1.4 -3.6,3.5 -4,6.3 m 10.3,-36.7 c -0.4,-0.3 -0.9,-0.6 -1.3,-1 -11.1,-9.7 -16.6,-15.3 -30.8,-11.6 2.6,3.1 5.6,6.8 5.8,7.1 0.3,0.4 4.5,5.5 7.2,12.8 3.8,10.1 4,19.1 0.6,26 -2.6,5.2 -25,24.1 -34.4,32 -12.7,10.5 -27.3,22.2 -32.7,25.7 -4.1,9.1 -7.4,18.4 -9.9,25.6 -1.1,3.1 -2.1,5.8 -2.9,7.9 -2.9,7.4 -7.6,10.5 -11.6,10.5' stroke-width='1.76' stroke-linecap='round'/></g></svg>";
  const link = (href, text) =>
    `<a href="${href}" target="_blank" rel="noopener"
        style="color:#fff;text-decoration:none;opacity:.85">${text}</a>`;
  const bar = document.createElement("header");
  bar.setAttribute("style",
    "display:flex;flex-wrap:wrap;align-items:center;gap:6px 18px;" +
    "padding:8px 16px;background:#1d2b36;color:#fff;" +
    "font:15px/1.3 system-ui,-apple-system,Segoe UI,Roboto,sans-serif");
  bar.innerHTML =
    `<a href="${site}" target="_blank" rel="noopener"
        style="display:flex;align-items:center;gap:10px;color:#fff;text-decoration:none">
       <span style="display:block;width:84px;height:40px">${logo}</span>
       <span><b style="font-size:18px">SwitchRoo</b><br>
         <span style="opacity:.7;font-size:13px">by MakerRoo</span></span></a>
     <span style="flex:1"></span>` +
    link(`${docs}/`, "Docs") +
    link(`${docs}/setup/settings/`, "Settings explained") +
    link(`${docs}/setup/troubleshooting/`, "Troubleshooting") +
    link(`${github}/switchroo-firmware`, "Source code") +
    link(`${github}/makerroo-firmware`, "Firmware files");
  const svg = bar.querySelector("svg");
  svg.setAttribute("width", "100%");
  svg.setAttribute("height", "100%");
  document.body.prepend(bar);
})();
