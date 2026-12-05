#!/usr/bin/env python3
"""Builds the docs site (plain HTML, no dependencies) into docs/. Run: python3 tools/mkdocs.py"""
import os, html

OUT = os.path.join(os.path.dirname(__file__), '..', 'docs')
SITE = 'Paddy'
NAV = [('index', 'Home'), ('quickstart', 'Quickstart'), ('connect-printer', 'Connect your printer'),
       ('server', '1. Set up the server'), ('clients', '2. Set up a screen'), ('tab5-install', 'Tab5 install'), ('remote-access', 'Away from home'),
       ('printing', 'Print'), ('alerts', 'Alerts'), ('api', 'API'), ('security', 'Security'), ('using-paddy', 'Using Paddy'), ('troubleshooting', 'Troubleshooting'), ('printers', 'Printers'), ('faq', 'FAQ')]

CSS = """
:root{--bg:#f4f6f9;--fg:#0f1218;--dim:#566070;--card:#e8ecf1;--card2:#dce1e8;--line:#cfd5de;--acc:#1a6dff;--code:#e8ecf1;--glow:#1a6dff;--gm:12%}
@media (prefers-color-scheme:dark){:root{--bg:#101114;--fg:#f5f6f8;--dim:#a6adb8;--card:#1c1e23;--card2:#282b31;--line:#33363e;--acc:#4d8dff;--code:#1c1e23;--glow:#1f74ff;--gm:22%}}
*{box-sizing:border-box}
html{background:var(--bg)}
body{margin:0;color:var(--fg);font:18px/1.6 ui-sans-serif,system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;min-height:100vh;
 background:radial-gradient(ellipse 80% 520px at 50% 0,color-mix(in srgb,var(--glow) var(--gm),var(--bg)),var(--bg) 78%) no-repeat,var(--bg)}
a{color:var(--acc)}
header{padding:16px 20px;display:flex;flex-wrap:wrap;gap:12px 28px;align-items:center;max-width:1000px;margin:0 auto}
.brand{display:flex;align-items:center;gap:12px;font-size:26px;font-weight:800;letter-spacing:-.5px;color:var(--fg);text-decoration:none}
.brand img{width:auto;height:40px;border:0;border-radius:0}
nav{display:flex;flex-wrap:wrap;gap:6px;font-size:15px}
nav a{text-decoration:none;color:var(--dim);padding:7px 14px;border-radius:999px}
nav a:hover{background:var(--card)}nav a[aria-current]{background:var(--acc);color:#fff;font-weight:600}
main{max-width:760px;margin:0 auto;padding:20px 20px 80px}
h1{font-size:40px;line-height:1.15;margin:.3em 0 .4em;letter-spacing:-1px}
h2{font-size:25px;margin:1.9em 0 .4em;letter-spacing:-.3px}h3{font-size:19px;margin:1.4em 0 .3em}
.lead{font-size:21px;color:var(--dim)}
code,pre{font:15px/1.5 ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;background:var(--code);border-radius:12px}
code{padding:2px 7px}pre{padding:16px 18px;overflow:auto;border:1px solid var(--line)}pre code{padding:0;background:none}
table{border-collapse:separate;border-spacing:0;width:100%;margin:1.2em 0;font-size:16px;background:var(--card);border-radius:18px;overflow:hidden}
th,td{border-bottom:1px solid var(--line);padding:11px 16px;text-align:left;vertical-align:top}tr:last-child td{border-bottom:0}th{color:var(--dim);font-weight:600;font-size:14px;text-transform:none}
img{max-width:100%;height:auto;border-radius:18px;border:1px solid var(--line)}
figure{margin:1.4em 0}figcaption{font-size:15px;color:var(--dim);margin-top:8px}
.note{background:var(--card);border-radius:18px;border-left:6px solid var(--acc);padding:14px 20px;margin:1.4em 0}
.warn{border-left-color:#f6b73c}
footer{max-width:1000px;margin:0 auto;padding:28px 20px;font-size:14px;color:var(--dim);text-align:center}
.row{display:flex;gap:18px;flex-wrap:wrap;align-items:flex-start}.row figure{flex:1 1 220px;margin:0}
ol li,ul li{margin:.35em 0}
.hero{text-align:center;padding:30px 0 10px}.hero img{width:auto;height:110px;border:0;border-radius:0}
.hero h1{font-size:46px}.hero .lead{max-width:620px;margin:0 auto}
@media (prefers-reduced-motion:no-preference){.hero img{animation:spin 1.2s cubic-bezier(.3,.7,.2,1) both}}
@keyframes spin{from{transform:rotate(-120deg);opacity:0}to{transform:none;opacity:1}}
"""

def page(slug, title, body):
    nav = ''.join(f'<a href="{s}.html"{" aria-current=page" if s==slug else ""}>{t}</a>' for s, t in NAV)
    return f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{html.escape(title)} | Paddy</title><link rel="icon" type="image/png" sizes="32x32" href="img/favicon-32.png"><link rel="icon" type="image/png" sizes="16x16" href="img/favicon-16.png"><link rel="apple-touch-icon" href="img/icon.png"><meta property="og:image" content="img/og.png"><meta property="og:title" content="{html.escape(title)} | Paddy"><link rel="stylesheet" href="style.css"></head>
<body><header><a class="brand" href="index.html"><img src="img/mascot.png" alt="">Paddy</a><nav>{nav}</nav></header>
<main>{body}</main>
<footer>Paddy for Bambu Lab printers. Unofficial. Not affiliated with or endorsed by Bambu Lab. MIT license.</footer>
</body></html>"""

P = {}

P['index'] = ('A touch screen for your Bambu Lab printer', """
<div class="hero"><img src="img/mascot.png" alt="Paddy, a smiling touch screen with raised arms"><h1>A touch screen for your Bambu Lab printer</h1>
<p class="lead">Paddy shows your printer's progress and controls on any phone, tablet or wall screen. It talks to the printer over your home network, so printer firmware updates don't break it.</p></div>
<div class="row">
<figure><img src="img/home.jpg" alt="Paddy's home screen during a print on a wide screen"><figcaption>On a tablet or wall screen.</figcaption></figure>
<figure style="flex:0 1 180px"><img src="img/phone.jpg" alt="Paddy's home screen on a phone held upright"><figcaption>On a phone.</figcaption></figure>
</div>
<p>Paddy is one small program with no other software to install. You run it on a Raspberry Pi, a spare computer, a NAS or a container. Then you open its address in a browser on any screen you like.</p>
<h2>What you can do</h2>
<ul>
<li>See progress, time left, layer, temperatures and filament at a glance.</li>
<li>Pause, resume and stop a print. Stop needs a press and hold, so you can't hit it by accident.</li>
<li>Turn the light on and off, change temperatures, fan and speed.</li>
<li>Watch the camera on P1 and A1 printers.</li>
</ul>
<h2>Where to start</h2>
<h2>The two parts</h2>
<p>Paddy has a <b>server</b> and one or more <b>screens</b> (clients). The server talks to the printer. A screen shows the interface and sends your taps to the server. You can open as many screens as you like, and the printer only sees the server.</p>
<table><tr><th>You want to</th><th>Go to</th></tr>
<tr><td>See it before you set anything up</td><td><a href="quickstart.html">Quickstart</a> (about 5 minutes, no printer needed)</td></tr>
<tr><td>Connect your own printer</td><td><a href="connect-printer.html">Connect your printer</a> (about 10 minutes)</td></tr>
<tr><td>Run the server all the time</td><td><a href="server.html">Set up the server</a></td></tr>
<tr><td>Add a screen (phone, tablet, Tab5)</td><td><a href="clients.html">Set up a screen</a></td></tr>
</table>
<div class="note"><b>Status:</b> pre-1.0. Paddy is tested against a simulated printer, not yet against real hardware. The P1S is the first target. Starting prints and browsing files are not built yet.</div>
""")

P['quickstart'] = ('Quickstart', """
<h1>Quickstart</h1>
<p class="lead">Run Paddy with a pretend printer. It takes about 5 minutes and needs no printer.</p>
<h2>Before you start</h2>
<p>You need <a href="https://go.dev/dl/">Go</a> (version 1.22 or newer) and Git.</p>
<h2>Steps</h2>
<ol>
<li>Get the code and start the demo:
<pre><code>git clone https://github.com/JesseWebDotCom/paddy
cd paddy
go run . --demo</code></pre></li>
<li>Look at the terminal. It prints a line that starts <code>Your Paddy PIN is</code>.</li>
<li>Open <code>http://localhost:8080</code> in a browser and type that PIN.</li>
</ol>
<p>You'll know it worked when you see a print at about a third done, with a moving camera picture. Try Pause. A confirmation appears, and after you confirm, the status changes to Paused.</p>
<h2>Next</h2>
<p>Ready for your own printer? Go to <a href="connect-printer.html">Connect your printer</a>.</p>
""")

P['connect-printer'] = ('Connect your printer', """
<h1>Connect your printer</h1>
<p class="lead">Paddy needs three things from your printer: its IP address, its serial number and its access code. It takes about 10 minutes.</p>
<div class="note warn"><b>Read this first.</b> Paddy needs <b>LAN Only Mode</b> and <b>Developer Mode</b> on. While LAN Only Mode is on, cloud features stop working, such as printing remotely from the Bambu Handy app. Your slicer still works on your home network. You can turn both modes off again at any time.</div>
<h2>Turn on the local modes</h2>
<ol>
<li>On the printer's screen, open the network settings (WLAN).</li>
<li>Turn on <b>LAN Only Mode</b>.</li>
<li>Turn on <b>Developer Mode</b>.</li>
</ol>
<p>Menu names change a little between firmware versions. If you can't find them, check <a href="https://wiki.bambulab.com/">Bambu Lab's wiki</a> for your model.</p>
<h2>Find the three details</h2>
<table><tr><th>Detail</th><th>Where to find it</th></tr>
<tr><td>IP address</td><td>The printer's network settings, or your router's list of devices.</td></tr>
<tr><td>Access code</td><td>The printer's network settings. It is 8 characters.</td></tr>
<tr><td>Serial number</td><td>The printer's device info, or the sticker on the printer.</td></tr>
</table>
<p>Give the printer a fixed address in your router so the IP address never changes.</p>
<h2>Start Paddy</h2>
<pre><code>PADDY_PRINTER_IP=192.0.2.40 \\
PADDY_SERIAL=01P00A000000000 \\
PADDY_ACCESS_CODE=12345678 \\
./paddy</code></pre>
<p>Use your own values. The first start prints a PIN. Open <code>http://localhost:8080</code> (or the address of the machine running Paddy) and type it. You'll know it worked when the top left says <b>Online</b>.</p>
<h2>If it doesn't connect</h2>
<p>See <a href="troubleshooting.html">Troubleshooting</a>. Paddy also prints a plain message in its log that says what to check.</p>
""")

P['server'] = ('Set up the server', """
<h1>Set up the server</h1>
<p class="lead">The server is the part that talks to your printer. It is one file. Run it once, on a machine that stays on. Screens then connect to it (<a href="clients.html">next: set up a screen</a>). Put it on any machine that stays on and is on the same network as your printer.</p>
<table><tr><th>Where</th><th>Good for</th></tr>
<tr><td><a href="#pi">Raspberry Pi or Linux machine</a></td><td>The usual choice. Uses about 10 MB of memory.</td></tr>
<tr><td><a href="#docker">Docker</a></td><td>If you already run containers.</td></tr>
<tr><td><a href="#lxc">LXC container or VM</a></td><td>Proxmox and similar. Same as Linux.</td></tr>
<tr><td><a href="#mac">Mac or Windows PC</a></td><td>Trying it, or a desk setup.</td></tr>
</table>
<h2 id="build">Get the program</h2>
<p>There are no downloads yet. Build it from the code. You need Go 1.22 or newer.</p>
<pre><code>git clone https://github.com/JesseWebDotCom/paddy
cd paddy
make dist</code></pre>
<p>This makes ready-to-run files in <code>dist/</code> for Linux (arm64, armv7, amd64) and macOS. Pick the one for your machine. A Raspberry Pi 4 or 5 on a 64-bit system uses <code>paddy-linux-arm64</code>. Copy it to the machine as <code>/usr/local/bin/paddy</code>.</p>
<h2 id="quick">Quick install on Linux (about 3 minutes)</h2>
<p>This sets up Paddy as a service that starts at boot. Run it on the machine that will host Paddy, from the folder you built in.</p>
<pre><code>make release
sudo bash dist/install.sh --binary dist/paddy-linux-arm64</code></pre>
<p>Use the file that matches your machine (<code>arm64</code> for a Raspberry Pi 4 or 5 on a 64-bit system, <code>amd64</code> for most PCs). It asks for your printer's IP address, serial number and access code, then prints the addresses to open and your PIN. Run it again any time: it keeps your settings and PIN. To remove it: <code>sudo bash dist/install.sh --uninstall</code>. Add <code>--dry-run</code> to see what it would do first.</p>
<p>To skip the questions, set <code>PADDY_PRINTER_IP</code>, <code>PADDY_SERIAL</code> and <code>PADDY_ACCESS_CODE</code> before the command. The access code is never taken as an option, so it does not show in the process list.</p>
<p>Check it is running with <code>curl http://localhost:8080/healthz</code>. <code>paddy --version</code> prints the version.</p>
<h2 id="pi">By hand (Raspberry Pi or Linux)</h2>
<ol>
<li>Copy the example settings and fill them in:
<pre><code>sudo cp deploy/paddy.env.example /etc/paddy.env
sudo nano /etc/paddy.env</code></pre></li>
<li>Keep the settings private:
<pre><code>sudo chmod 600 /etc/paddy.env</code></pre></li>
<li>Install and start the service:
<pre><code>sudo cp deploy/paddy.service /etc/systemd/system/
sudo systemctl enable --now paddy</code></pre></li>
</ol>
<p>Your PIN is made the first time it starts. Read it with <code>sudo cat /var/lib/paddy/pin</code>. Check the service with <code>systemctl status paddy</code>. Open <code>http://&lt;machine-address&gt;:8080</code> from any device on your network.</p>
<h2 id="docker">Docker</h2>
<pre><code>docker build -t paddy .
docker run -d --name paddy --restart unless-stopped --network host \\
  -v paddy-data:/data \\
  -e PADDY_PRINTER_IP=192.0.2.40 -e PADDY_SERIAL=01P00A000000000 \\
  -e PADDY_ACCESS_CODE=12345678 paddy</code></pre>
<h2 id="lxc">LXC container or VM</h2>
<p>Follow the Linux steps above inside the container. Give it a network address on the same network as the printer.</p>
<h2 id="mac">Mac or Windows PC</h2>
<p>Run <code>./paddy</code> in a terminal with the three settings. It stops when you close the terminal.</p>
<h2>Settings reference</h2>
<table><tr><th>Setting</th><th>Flag</th><th>Meaning</th></tr>
<tr><td><code>PADDY_PRINTER_IP</code></td><td><code>--printer</code></td><td>The printer's address.</td></tr>
<tr><td><code>PADDY_SERIAL</code></td><td><code>--serial</code></td><td>The printer's serial number.</td></tr>
<tr><td><code>PADDY_ACCESS_CODE</code></td><td><code>--code</code></td><td>The printer's access code.</td></tr>
<tr><td><code>PADDY_HA_BROKER</code>, <code>PADDY_HA_USER</code>, <code>PADDY_HA_PASSWORD</code></td><td><code>--ha-broker</code>, <code>--ha-user</code>, <code>--ha-tls</code></td><td>Show Paddy in Home Assistant through its MQTT broker. See <a href="api.html">API</a>.</td></tr>
<tr><td><code>PADDY_VIEW_PIN</code></td><td><code>--view-pin</code></td><td>A second PIN for view-only screens. See <a href="security.html">Security</a>.</td></tr>
<tr><td><code>PADDY_NTFY_URL</code></td><td><code>--ntfy</code></td><td>One shared <a href="https://ntfy.sh">ntfy</a> topic that gets every alert. See <a href="alerts.html">Alerts</a>.</td></tr>
<tr><td><code>PADDY_NTFY_SERVER</code></td><td><code>--ntfy-server</code></td><td>The ntfy server new people get a topic on. Default <code>https://ntfy.sh</code>. Run your own to keep alerts private.</td></tr>
<tr><td><code>PADDY_WEBHOOK_URL</code></td><td><code>--webhook</code></td><td>Send the same alerts as JSON to this URL.</td></tr>
<tr><td><code>PADDY_NAME</code></td><td><code>--name</code></td><td>What to call the printer on screen, for example <code>Garage printer</code>. Default: the model.</td></tr>
<tr><td><code>PADDY_MODEL</code></td><td><code>--model</code></td><td>P1S, P1P, A1, A1M, X1C, X1E or H2D. Default P1S.</td></tr>
<tr><td><code>PADDY_LISTEN</code></td><td><code>--listen</code></td><td>Where Paddy serves. Default <code>:8080</code>.</td></tr>
<tr><td><code>PADDY_PIN</code></td><td><code>--pin</code></td><td>The sign-in PIN, 6 to 12 digits. Made for you the first time if empty. See <a href="security.html">Security</a>.</td></tr>
<tr><td><code>PADDY_DATA</code></td><td><code>--data</code></td><td>Folder for the PIN, signed-in screens and certificate. Default <code>paddy-data</code>.</td></tr>
<tr><td></td><td><code>--https</code></td><td>Serve https with a certificate Paddy makes itself.</td></tr>
<tr><td></td><td><code>--no-auth</code></td><td>Turns sign-in off. Not recommended.</td></tr>
<tr><td><code>PADDY_MDNS_NAME</code></td><td><code>--mdns-name</code></td><td>The name the server announces on your network so a Tab5 can find it. Default <code>Paddy</code>.</td></tr>
<tr><td></td><td><code>--no-mdns</code></td><td>Do not announce the server on the network. A Tab5 then needs the address typed in.</td></tr>
<tr><td><code>PADDY_CERT</code>, <code>PADDY_KEY</code></td><td><code>--cert</code>, <code>--key</code></td><td>Serve over https. See <a href="clients.html">Set up a screen</a>.</td></tr>
</table>
""")

P['clients'] = ('Set up a screen', """
<h1>Set up a screen</h1>
<p class="lead">A screen (a client) shows Paddy and sends your taps to the server. Set up the <a href="server.html">server</a> first. Then pick your screen.</p>
<table><tr><th>Screen</th><th>What you do</th><th>Status</th></tr>
<tr><td>Phone, tablet, old iPad, computer</td><td>Open the server's address in a web browser. No install needed.</td><td>Works now</td></tr>
<tr><td>M5Stack Tab5</td><td>Flash the Paddy Tab5 app from your browser over USB. See <a href="tab5-install.html">Tab5 install</a>.</td><td>Test build, not yet run on a real Tab5</td></tr>
</table>
<h2 id="browser">Any device with a web browser</h2>
<p>Paddy fits itself to the screen and turns when you turn the device. The camera is a normal picture stream, so it works in every browser.</p>
<h3>Open it and sign in</h3>
<p>In the device's browser, open the address of the machine running Paddy, for example <code>http://192.0.2.10:8080</code>. The device must be on the same network. Type the server's PIN once, or tap <b>Ask a signed-in screen</b> and approve it from a screen that is already signed in. The device remembers it. See <a href="security.html">Security</a> for how to find the PIN and remove a screen.</p>
<h2>Install it as an app</h2>
<p>Installing gives Paddy its own icon and a full screen with no browser bars.</p>
<table><tr><th>Device</th><th>Steps</th></tr>
<tr><td>iPhone or iPad (Safari)</td><td>Tap Share, then <b>Add to Home Screen</b>. Works on a plain <code>http</code> address.</td></tr>
<tr><td>Android (Chrome)</td><td>Open the menu, then <b>Install app</b> or <b>Add to Home screen</b>. Chrome offers the full install only over https.</td></tr>
<tr><td>Computer (Chrome or Edge)</td><td>Click the install icon in the address bar. Needs https.</td></tr>
</table>
<h2>Use https</h2>
<p>Browsers only allow some app features, such as the full install, the offline copy and keeping the screen awake, on https. There are two easy ways:</p>
<ul>
<li>Use <a href="remote-access.html">Tailscale</a>. It gives you an https address with one command.</li>
<li>Start Paddy with <code>--https</code>. It makes its own certificate, and each browser warns once. Accept the warning.</li>
<li>Or give Paddy a certificate: <code>./paddy --cert cert.pem --key key.pem</code>.</li>
</ul>
<h2>A screen on the wall</h2>
<ol>
<li>Install Paddy as an app on an old tablet.</li>
<li>In the tablet's settings, set the screen to never sleep. (Over https, Paddy asks the device to stay awake by itself.)</li>
<li>Plug the tablet into power.</li>
</ol>
<h2>Orientation and size</h2>
<p>Paddy keeps text large on every screen. A wide screen shows a wide layout. A phone held upright shows a tall layout with the camera on top. Buttons stay big and spaced apart on all of them.</p>
<h2 id="tab5">M5Stack Tab5</h2>
<div class="note warn"><b>Test build.</b> The Tab5 app builds and its logic is tested on a computer, but it has never run on a real Tab5. Expect problems and please report them.</div>
<h3>What the Tab5 app does (version 0.3.0)</h3>
<p>Status, pause, resume and stop, the camera, controls, filaments, move and extrude, history, maintenance, activity, printer notices, photos, the "Want alerts about this print?" prompt, view-only screens, an idle clock screen, and a clean-screen mode. It does <b>not</b> yet have the print library, queue, skip objects, timelapse, costs, or managing people and webhook alerts. Use a phone or tablet for those.</p>
<p>The Tab5 does not know your time zone. Until you set <b>Time zone offset</b> in <b>Settings, Sounds and units</b>, its clock, "Done at" times and quiet hours show UTC. The idle screen choice (Off, 2, 5 or 10 minutes) is in <b>Settings, Display</b>. A view-only change to a screen's role takes up to a minute to reach it.</p>
<p>The Tab5 is a small touch computer with a 5 inch 1280 by 720 screen. It has no web browser, so it runs its own Paddy app. You install the app from your browser over USB. The steps are on the <a href="tab5-install.html">Tab5 install</a> page.</p>
<p>On first start, the Tab5 asks for your Wi-Fi and finds the Paddy server by itself, or you type its address. Then you type the PIN once. After that it opens Paddy every time it powers on. If it can't reach the server, it shows a large "Paddy is offline" message and reconnects by itself.</p>
""")

P['tab5-install'] = ('Tab5 install', """
<h1>Install Paddy on the M5Stack Tab5</h1>
<p class="lead">Plug the Tab5 into your computer with USB, press <b>Install</b> in Chrome or Edge, and wait a few minutes. Then give it your Wi-Fi and the PIN.</p>
<div class="note warn"><b>This is a test build.</b> It compiles and its logic passes tests on a computer, but it has never run on a real Tab5. The Wi-Fi, screen, touch, camera and speaker code is untested on the device. If something fails, you can put the factory firmware back with M5Stack's own tools.</div>
<h2>What you need</h2>
<ul>
<li>An M5Stack Tab5, the 5 inch 1280 by 720 model.</li>
<li>A USB-C cable that carries data, not only power.</li>
<li>A computer with <b>Chrome</b> or <b>Edge</b>. Safari and Firefox can't talk to USB devices.</li>
<li>The <a href="server.html">Paddy server</a> running on your network, and its PIN.</li>
</ul>
<h2>Install</h2>
<ol>
<li>Plug the Tab5 into your computer.</li>
<li>Put the Tab5 in download mode. M5Stack's Tab5 page says to hold the power button until the green light blinks, then let go.</li>
<li>Press the button below. Pick the new USB serial port in the list. Press <b>Install</b> and wait until it says it is done.</li>
<li>Unplug the cable and power the Tab5 on.</li>
</ol>
<p>
<esp-web-install-button manifest="firmware/manifest.json">
<button slot="activate" class="btn">Install Paddy on the Tab5</button>
<span slot="unsupported">This browser can't install over USB. Open this page in Chrome or Edge on a computer.</span>
<span slot="not-allowed">USB install needs a secure page. Open this page over https.</span>
</esp-web-install-button>
</p>
<script type="module" src="firmware/ewt/install-button.js"></script>
<p>The installer files are part of this site, so the page loads nothing from other sites. The firmware is one file, <a href="firmware/paddy-tab5.bin">paddy-tab5.bin</a> (about 2.2 MB). Its SHA-256 is in <a href="firmware/paddy-tab5.sha256">paddy-tab5.sha256</a>. The installer's "erase" box wipes the Tab5's flash, including M5Stack's demo app and any saved Wi-Fi. Leave it off to keep your settings when you update.</p>
<h2>First start</h2>
<figure><img src="img/tab5-setup.jpg" alt="The first-start page with fields for the Wi-Fi name, the Wi-Fi password and the server address, and an on-screen keyboard"><figcaption>First start, drawn by the simulator (not a photo of a Tab5).</figcaption></figure>
<ol>
<li>Type your Wi-Fi name and password. The Tab5 joins 2.4 GHz Wi-Fi only.</li>
<li>If the Paddy server is on the same network, the Tab5 finds it and offers <b>Use found server</b>. If it doesn't, type the address, for example <code>192.0.2.10:8080</code>.</li>
<li>Press <b>Save and connect</b>. Type the server's PIN on the number pad. You only do this once.</li>
</ol>
<p>The Tab5 keeps the Wi-Fi and the sign-in in its flash and starts Paddy by itself after that. To change them later, open Settings, then Printer &amp; network.</p>
<h2>What it looks like</h2>
<div class="row">
<figure><img src="img/tab5-home.jpg" alt="The Tab5 home screen during a print"><figcaption>Home during a print.</figcaption></figure>
<figure><img src="img/tab5-pin.jpg" alt="The PIN pad"><figcaption>The PIN pad.</figcaption></figure>
</div>
<div class="row">
<figure><img src="img/tab5-offline.jpg" alt="The Can't connect message"><figcaption>When the server can't be reached.</figcaption></figure>
<figure><img src="img/tab5-printer-offline.jpg" alt="The Printer offline message with the last seen time"><figcaption>When the printer is off.</figcaption></figure>
</div>
<p>The full-screen messages are "Connecting to Wi-Fi", "Can't connect", "Wrong access code", "Printer offline" and "Enter your PIN". Each one is big enough to read from across the room, and each goes away by itself when the connection returns. The pictures are drawn by the same screen code that runs on the Tab5, in a simulator on a computer.</p>
<h2>Motion</h2>
<p>The screen is static by default, with a flat tint for the print state. Small motion (the ring around the progress circle, the blinking dots, the progress arc) is on until you switch <b>Animations</b> off in Settings, Display. Nobody has measured the frame rate on a real Tab5 yet, so treat the animations as unproven.</p>
<h2>What is not real yet</h2>
<ul>
<li>It has never run on a Tab5. Wi-Fi through the Tab5's second chip, the screen start-up, touch, the camera decoder speed and the speaker are all untested.</li>
<li>The build is for the Tab5 with an ESP32-P4 chip of revision 1.x (the units sold in 2025). A unit with a newer chip revision refuses this image and needs a separate build.</li>
<li>The Tab5 talks to the server over plain http. An <code>https</code> server address is not supported on the Tab5 yet.</li>
<li>The "Done at" clock time on the home screen is left out, because the Tab5 does not know your time zone. It shows the remaining time and the layer.</li>
<li>Theme is Dark or Light. There is no Auto on the Tab5.</li>
<li>The camera preview on the home screen is scaled by the processor and may be slow. The full-screen camera is the better view.</li>
<li>The chime when a print finishes plays through the speaker at a fixed volume that is set when you build.</li>
</ul>
<h2>Build it yourself</h2>
<p>You need ESP-IDF 6.1 (tested with v6.1.1) installed for the ESP32-P4, and an internet connection for the first build.</p>
<pre><code>git clone https://github.com/JesseWebDotCom/paddy
cd paddy
IDF_PATH=$HOME/esp/esp-idf-6.1.1 bash tab5/build.sh</code></pre>
<p>That builds the app and writes <code>docs/firmware/paddy-tab5.bin</code> and the manifest. To check the logic without a Tab5, run <code>make -C tab5/tests</code> for the unit tests and <code>bash tab5/tests/live.sh</code> to test against the real server in demo mode. <code>make -C tab5/sim</code> draws every screen to PNG files.</p>
""")

P['remote-access'] = ('Away from home', """
<h1>Away from home</h1>
<p class="lead">With LAN Only Mode on, the Bambu cloud can't reach your printer. To check a print from outside your house, use a private network such as Tailscale.</p>
<div class="note"><b>Keep it private.</b> Paddy asks for a PIN, but it controls a real machine. Don't put it on the open internet. Use a private network like this one. See <a href="security.html">Security</a>.</div>
<h2>With Tailscale (about 10 minutes)</h2>
<ol>
<li>Install <a href="https://tailscale.com/download">Tailscale</a> on the machine running Paddy and on your phone. Sign in to the same account on both.</li>
<li>On the machine running Paddy, publish it over https inside your private network:
<pre><code>tailscale serve --bg 8080</code></pre></li>
<li>Open the address Tailscale prints (it ends in <code>.ts.net</code>) on your phone.</li>
</ol>
<p>You'll know it worked when the page loads away from your home Wi-Fi. This address uses https, so you can also install Paddy as an app on Android and keep the screen awake.</p>
<p>Check Tailscale's own <a href="https://tailscale.com/kb/1242/tailscale-serve">Serve documentation</a> if the command differs on your version.</p>
""")

P['printing'] = ('Print from Paddy', """
<h1>Print from Paddy</h1>
<p class="lead">Upload a sliced file, check it against what is loaded in the AMS, and start it from any screen. You can also queue prints, schedule one to finish when you need it, skip a failed object, and record a timelapse.</p>
<div class="note warn"><b>New and not yet tested on a real printer.</b> This part of Paddy follows the public notes on how Bambu Lab printers accept files and print commands. It was tested against a pretend printer, not a real one. Watch the first layer of the first few prints, and tell us what you see in an <a href="https://github.com/JesseWebDotCom/paddy/issues">issue</a>. Printing from the AMS with several colors is the least certain part.</div>
<h2>Add a file</h2>
<ol>
<li>In Bambu Studio, slice your model and choose <b>Export plate sliced file</b>. You get a <code>.gcode.3mf</code> file.</li>
<li>In Paddy, open <b>Settings, Print</b> (or tap <b>Print</b> on the Home screen when idle) and tap <b>Upload</b>.</li>
<li>Choose the file. Paddy reads it and shows a preview, the print time, the filament it uses and how many objects are on the plate.</li>
</ol>
<p>A file that was not sliced is refused with a message that says so. The limit is 200 MB per file. Files are kept on the Paddy server, not on your phone.</p>
<h2>Start a print</h2>
<ol>
<li>Tap the file. If it has several plates, pick one.</li>
<li>For each color, pick the AMS slot that holds it. Paddy suggests a slot with the same material. A single-color print can use the <b>Spool holder</b> instead.</li>
<li>Turn the options on or off: level the bed, flow calibration, vibration compensation, timelapse on the printer.</li>
<li>Tap <b>Start print</b>. Paddy checks the printer is idle, that each slot has filament, that the material matches, and gives a rough warning if a spool may be too empty. Read it, make sure the plate is clear, and confirm.</li>
</ol>
<p>Paddy then sends the file to the printer if it is not already there, and tells the printer to start. If something fails you get a plain message and nothing starts. The cost under the time (filament and power) shows once you enter your prices in <b>Settings, Costs & timelapse</b>.</p>
<h2>The heat icons and the filament chip</h2>
<p>On the print screen each heat number has an icon: a nozzle, a heated bed, and a chamber box if your printer has a chamber sensor (the P1S does not). Green means at target, amber means heating, grey means cold. Under the time left, a small chip shows the spool in use: its color, type and how much is left. It turns red when the spool is low and amber when the print needs more than is left (Paddy assumes a 1 kg spool). From a spool holder the printer does not say, so the chip says unknown. Tap the chip to open Filaments.</p>
<h2>Find a model, or send a link</h2>
<p>Tap <b>Find</b> on the Print page. You see a big QR code for MakerWorld, Printables, Thingiverse and Thangs. Scan one with your phone, pick a model and download its file. In <b>Settings</b> you can change the list. Then add the file two ways: choose it on <code>/send</code> on your phone, or paste a direct link ending in <code>.3mf</code>, <code>.stl</code> or <code>.gcode</code> under <b>Paste a link</b>. Links to model pages do not work, because the sites block downloads from other programs.</p>
<p>Paddy only downloads from https links to the allowed sites, never to an address inside your home, and stops files that are too large or are not what they claim. Downloading never starts a print. An <code>.stl</code> is only a shape: it has to be sliced in Bambu Studio or Orca before it can print.</p>
<h2>Will this work?</h2>
<p>When you open a file, Paddy checks it against your printer: the model it was sliced for, the nozzle, the filament type, color and amount in each slot, and a warning for ABS on a printer with no heated chamber. Each problem is one plain sentence with a next step. A <b>blocker</b> turns Start into a confirm, and the owner can choose to start anyway on the web. The Tab5 shows the same text.</p>
<h2>Print a file already on the printer</h2>
<p>Open <b>Print</b> and tap <b>On the printer</b>. Paddy lists the <code>.3mf</code> files it can see. Paddy cannot read those files, so it cannot check filament or show objects. You choose the spool yourself.</p>
<h2>Queue and schedule</h2>
<ul>
<li><b>Queue</b> puts a print on a list. When a print ends, Paddy asks "Is the plate clear?" and, if you say yes, starts the next one. It never starts a queued print by itself.</li>
<li><b>Schedule</b> starts a print at a time you choose, or works backward from when you want it <b>finished</b> (using the file's time, corrected by your past prints). You must say the plate is clear and that you want it to start by itself. It only starts if the printer is idle then, and gives up if the printer is busy for 30 minutes.</li>
</ul>
<h2>Skip an object</h2>
<p>If one object on a plate fails, open <b>Details</b> during the print and tap <b>Skip objects</b>. Tap the failed object on the picture or in the list, then <b>Skip</b>. This needs the file in the Paddy library, because that is where the object positions come from. You cannot skip every object: use Stop for that.</p>
<h2>Timelapse</h2>
<p>Turn on <b>Settings, Costs & timelapse, Timelapse</b>. During each print, Paddy keeps the camera on and saves a picture at every new layer (at most one every 4 seconds, up to 800). Watch it in <b>Settings, Timelapse</b>. Paddy keeps the last 5. The pictures play back as a video in the browser. There is no video file to download yet. It works on printers whose camera Paddy supports (P1 and A1).</p>
<h2>What is not here</h2>
<p>A live 3D view of the print, and filament inventory. Electricity cost uses your printer's average watts, not a measured number.</p>
""")

P['alerts'] = ('Alerts', """
<h1>Alerts</h1>
<p class="lead">When a print starts, Paddy asks if you want alerts. Say yes, pick your name, type your PIN, and you'll hear about it when it finishes, fails, runs out of filament or the printer goes offline.</p>
<h2>How it works for the people in your house</h2>
<ol>
<li>A print starts. Every open screen shows <b>Want alerts about this print?</b></li>
<li>Tap <b>Yes, alert me</b>. Pick your name, or tap <b>Someone new</b>.</li>
<li>Type your own PIN (4 to 8 digits). This is not the Paddy sign-in PIN. It just stops someone else from changing your alerts.</li>
<li>Done. You get alerts for this print. Tap <b>Alert me for every print</b> if you want them every time.</li>
</ol>
<p>The Alert me screen also has <b>Also first layer and almost done</b>. That adds two extra alerts: the first layer is finished (a good moment to check it), and the print is nearly complete. Everyone who is alerted also hears when the plate is cool.</p>
<p>The first person to answer closes the question on every screen. Tap <b>No thanks</b> to stop being asked about that print.</p>
<h2>Add yourself the first time</h2>
<p>Tap <b>Someone new</b>, type a name and a PIN, and choose how to be reached:</p>
<table><tr><th>Choice</th><th>What happens</th><th>Good for</th></tr>
<tr><td><b>This device</b></td><td>Your browser asks to show notifications, and alerts then pop up on this phone or computer even when Paddy is closed. No other app. Needs https, and on an iPhone you must add Paddy to the Home Screen first. The alert goes through your browser maker's push service (Apple, Google or Mozilla), which sees that a message was sent but not what it says.</td><td>Phones, once https is set up. Not tested on a real phone yet.</td></tr>
<tr><td><b>ntfy app</b></td><td>Paddy makes a private topic name and shows a QR code for it. Scan it with your phone, or install the free <a href="https://ntfy.sh">ntfy</a> app, tap +, and type the topic. Alerts then pop up like any notification.</td><td>Phones. The easiest way today.</td></tr>
<tr><td><b>Web address</b></td><td>Paddy sends a JSON message to an address you give it.</td><td>Home Assistant, a smart plug, your own script.</td></tr>
<tr><td><b>Later</b></td><td>No phone alerts yet. Screens still play tones.</td><td>Trying it out.</td></tr>
</table>
<p>Use <b>Settings, Alert people</b> to test, add a way to reach someone, or remove them. <b>Test</b> sends a sample alert so you know it works before a print needs it.</p>
<h2>What you get</h2>
<table><tr><th>When</th><th>Message</th></tr>
<tr><td>A print finishes</td><td>"Benchy is finished."</td></tr>
<tr><td>A print fails</td><td>"Benchy failed."</td></tr>
<tr><td>Filament runs out</td><td>"Filament ran out. Benchy is paused."</td></tr>
<tr><td>Filament is low (once per print)</td><td>"Filament is running low."</td></tr>
<tr><td>The printer stays offline for 2 minutes</td><td>"The printer is offline."</td></tr>
</table>
<p>A short Wi-Fi blip does not send anything.</p>
<div class="note warn"><b>Privacy.</b> By default, ntfy topics live on the public ntfy.sh server. That server sees the message text and the topic name, so the message leaves your home, and anyone who learns the topic can read it. Run your own ntfy server and start Paddy with <code>PADDY_NTFY_SERVER=https://ntfy.example.com</code> (or <code>--ntfy-server</code>) to keep alerts on your network. A web address you give Paddy gets the message too, so only use addresses you trust.</div>
<h2>One alert for the whole house</h2>
<p>If you want one shared destination that always gets every alert, no questions asked, set <code>PADDY_NTFY_URL</code> to a topic address or <code>PADDY_WEBHOOK_URL</code> to a web address. The JSON looks like this:</p>
<pre><code>{"event":"failed","printer":"Garage printer","job":"Benchy","message":"Benchy failed.","time":"2026-12-05T05:11:21Z"}</code></pre>
<p>The event is one of <code>done</code>, <code>failed</code>, <code>runout</code>, <code>lowfil</code> or <code>offline</code>.</p>
<h2>If nothing arrives</h2>
<ol>
<li>Open <b>Settings, Alert people</b> and tap <b>Test</b> next to your name. It says if the address can't be reached.</li>
<li>Check that you subscribed to the right topic in the ntfy app.</li>
<li>Check that the machine running Paddy can reach the internet (or your own ntfy server).</li>
<li>Look at Paddy's log for "Alert not sent" and the reason.</li>
</ol>
<p>Phone alerts without any extra app (web push) are planned. They need https and are not built yet.</p>
""")

P['api'] = ('API', """
<h1>API</h1>
<p class="lead">Everything the screens do goes through a small web API. You can use it from a script, Home Assistant or your own app.</p>
<p>The API is not tested against Home Assistant or any other tool here. The examples show the shape of each call.</p>
<h2>Sign in</h2>
<pre><code>curl -s -XPOST http://paddy.local:8080/api/login \\
  -H 'X-Paddy: 1' -d '{"pin":"12345678","name":"My script"}'</code></pre>
<p>The answer holds a <code>token</code>. Send it on every call as <code>Authorization: Bearer &lt;token&gt;</code>. A token lasts a year and can be removed in <b>Settings, Signed-in screens</b>. Every call that changes something also needs the header <code>X-Paddy: 1</code>.</p>
<p>Use the view-only PIN (see <a href="security.html">Security</a>) to get a token that can read but not control.</p>
<h2>Read</h2>
<table><tr><th>Call</th><th>What it returns</th></tr>
<tr><td><code>GET /healthz</code></td><td>No sign-in. <code>{"ok":"true","version":"...","printer":"online"}</code></td></tr>
<tr><td><code>GET /api/state</code></td><td>The printer's status: phase, job, percent, minutes left, layers, temperatures, fans, speed, light, AMS trays, error text and code, notices, what the model can do.</td></tr>
<tr><td><code>GET /api/events</code></td><td>The same state as a live stream (server-sent events), one message per change.</td></tr>
<tr><td><code>GET /api/camera</code></td><td>The camera as an MJPEG stream (P1 and A1).</td></tr>
<tr><td><code>GET /api/history</code></td><td>Recent prints, totals, maintenance counters, and how much longer prints really take than estimated.</td></tr>
<tr><td><code>GET /api/audit</code></td><td>Who changed what, newest first.</td></tr>
<tr><td><code>GET /api/snapshots</code></td><td>Photos taken when prints ended, newest first. Fetch one with <code>/api/snapshots/get?name=...</code>.</td></tr>
<tr><td><code>GET /api/library</code>, <code>/api/queue</code>, <code>/api/timelapse</code>, <code>/api/settings</code></td><td>The print library with plates, time and filament; the queue; timelapse recordings; the cost and timelapse settings.</td></tr>
<tr><td><code>GET /api/server</code></td><td>Version, uptime, addresses and how many screens are signed in.</td></tr>
</table>
<h2>Control</h2>
<p><code>POST /api/cmd</code> with a JSON body:</p>
<table><tr><th>Action</th><th>Body</th></tr>
<tr><td>Pause, resume, stop</td><td><code>{"action":"pause"}</code>, <code>"resume"</code>, <code>"stop"</code></td></tr>
<tr><td>Light</td><td><code>{"action":"light","on":true}</code></td></tr>
<tr><td>Speed</td><td><code>{"action":"speed","value":3}</code> (1 Silent to 4 Ludicrous)</td></tr>
<tr><td>Fan</td><td><code>{"action":"fan","kind":"part","value":50}</code> (<code>part</code>, <code>aux</code>, <code>exhaust</code>)</td></tr>
<tr><td>Temperature</td><td><code>{"action":"heat","kind":"nozzle","value":220}</code> (<code>nozzle</code> 0 to 300, <code>bed</code> 0 to 110)</td></tr>
<tr><td>Move, home, extrude</td><td><code>{"action":"move","kind":"X","value":10}</code>, <code>{"action":"home"}</code>, <code>{"action":"extrude","value":10}</code>. Only when the printer is idle, and extrude needs a nozzle of at least 170 degrees.</td></tr>
</table>
<p>Printing: <code>POST /api/library/upload</code> (a multipart file), <code>POST /api/library/fetch</code> with <code>{"url":"https://..."}</code> (adds a file, never prints), <code>POST /api/print/check</code> and <code>/api/print/start</code> with <code>{"source":"library","name":"Cubes.gcode.3mf","plate":1,"useAms":true,"ams":[0],"options":{"bedLeveling":true}}</code>, <code>/api/queue/add</code>, <code>/schedule</code> and <code>/start</code>, and <code>POST /api/print/skip</code> with <code>{"ids":[207]}</code>. A refused call answers with a plain message you can show a person.</p>
<h2>Home Assistant, built in</h2>
<p>Point Paddy at the MQTT broker Home Assistant uses and the printer shows up by itself, with sensors for state, progress, time left, temperatures, job and layer, a connection sensor, a light switch, and Pause, Resume and Stop buttons:</p>
<pre><code>PADDY_HA_BROKER=homeassistant.local PADDY_HA_USER=paddy PADDY_HA_PASSWORD=secret ./paddy</code></pre>
<p>Add <code>--ha-tls</code> if the broker uses TLS. The password is only read from <code>PADDY_HA_PASSWORD</code>, never from an option, so it does not show in the process list. This was tested against a pretend broker, not a real Home Assistant.</p>
<h2>Home Assistant with the API instead</h2>
<p>A sensor for progress (replace the token and address):</p>
<pre><code>rest:
  - resource: http://paddy.local:8080/api/state
    headers:
      Authorization: "Bearer YOUR_TOKEN"
    scan_interval: 30
    sensor:
      - name: "Printer progress"
        value_template: "{{ value_json.percent }}"
        unit_of_measurement: "%"
      - name: "Printer state"
        value_template: "{{ value_json.phase }}"</code></pre>
<p>To react to events instead of polling, set a webhook in the <a href="alerts.html">Alerts</a> page and use it as an automation trigger.</p>
""")

P['security'] = ('Security and sign-in', """
<h1>Security and sign-in</h1>
<p class="lead">Paddy can pause, stop and heat a real machine, so every screen must sign in with a PIN before it can see or control anything.</p>
<h2>How sign-in works</h2>
<ol>
<li>The first time the server starts, it makes an 8-digit PIN and prints it once in its log. It also saves it in the data folder (the file is named <code>pin</code>, readable only by the server).</li>
<li>Each screen types the PIN once. The server gives that screen its own long random key and remembers it. You don't type the PIN again on that screen.</li>
<li>Strangers who open the address see only a PIN pad. They get nothing else: no status, no camera, no controls.</li>
</ol>
<h2>Join without typing the PIN</h2>
<p>A new screen can ask a screen that is already signed in to let it join, the way a TV app signs in:</p>
<ol>
<li>On the new screen, tap <b>Ask a signed-in screen</b>. It shows a 4-digit code.</li>
<li>On a screen that is already signed in, you hear a tone and see a message. Open <b>Settings, Signed-in screens</b>.</li>
<li>Check that the code matches, then tap <b>Approve</b>. The new screen signs in by itself.</li>
</ol>
<p>This is the easiest way to set up a Tab5, which has no keyboard. A request expires after 5 minutes, and a stranger can't approve their own request. Only signed-in screens can approve.</p>
<h2>A view-only PIN</h2>
<p>Set a second PIN with <code>PADDY_VIEW_PIN</code> (6 to 12 digits, different from the main one). A screen that signs in with it can see everything but cannot pause, stop, move or change anything. A small "View only" tag shows in the top bar. Hand this PIN to guests or put it on a screen in a shared space. You can also change any screen from full control to view only in <b>Settings, Signed-in screens</b>, and approve a new screen as <b>View only</b> instead of <b>Approve</b>.</p>
<h2>Find your PIN</h2>
<table><tr><th>How you run it</th><th>Where to look</th></tr>
<tr><td>In a terminal</td><td>It is printed when Paddy starts, and saved in <code>paddy-data/pin</code>.</td></tr>
<tr><td>systemd</td><td><code>sudo cat /var/lib/paddy/pin</code></td></tr>
<tr><td>Docker</td><td><code>docker logs paddy</code> (first start) or the <code>/data/pin</code> file in the volume.</td></tr>
</table>
<p>To choose your own PIN, set <code>PADDY_PIN</code> to 6 to 12 digits. To get a new PIN, stop Paddy, delete the <code>pin</code> file and <code>devices.json</code>, and start it again. Every screen then has to sign in again.</p>
<h2>See and remove signed-in screens</h2>
<p>Open <b>Settings, Signed-in screens</b>. You see each screen, when it was last used, and a <b>Remove</b> button. Remove a lost phone or tablet there. That screen is locked out at once. <b>Sign out</b> signs out the screen you are holding.</p>
<h2>What stops guessing</h2>
<ul>
<li>After 5 wrong PINs from one address, the server makes that address wait 30 seconds, then longer each time, up to 15 minutes.</li>
<li>Each wrong try also takes a moment, so guessing is slow.</li>
<li>Screen keys are stored as one-way hashes, so a copy of the data folder does not give anyone a working key.</li>
</ul>
<h2>What stops other websites from controlling it</h2>
<p>The key lives in a cookie that is private to the page and is not sent from other sites. Commands also have to come from Paddy's own page. A web page you visit by accident can't press Stop for you.</p>
<h2>Use https</h2>
<p>On plain <code>http</code>, the PIN crosses your network without encryption. On a home network that is a small risk. Still, turn on https when you can:</p>
<ul>
<li><b>Easiest:</b> start Paddy with <code>--https</code>. It makes its own certificate in the data folder. Each browser shows a one-time warning, because nobody official signed the certificate. Accept it once on each screen.</li>
<li><b>No warnings:</b> use <a href="remote-access.html">Tailscale</a>, which gives a real certificate.</li>
<li><b>Your own certificate:</b> <code>--cert</code> and <code>--key</code>.</li>
</ul>
<h2>What this does not protect</h2>
<ul>
<li>Anyone who has the PIN, or who picks up a signed-in screen, can control the printer. Remove lost screens.</li>
<li>Your printer's own access code lives in the server's settings. Keep that file private (<code>chmod 600</code>), and keep the server machine up to date.</li>
<li>Don't put Paddy on the open internet. Use a private network.</li>
<li>Turning sign-in off with <code>--no-auth</code> lets anyone on your network control the printer. Only use it on a network you fully trust.</li>
</ul>
<h2>For app and Tab5 developers</h2>
<p>A native client can also pair: <code>POST /api/pair/request</code> with <code>{"name":"Tab5"}</code> and the header <code>X-Paddy: 1</code> returns an <code>id</code> and a <code>code</code>. Show the code, then poll <code>GET /api/pair/poll?id=...</code> every 2 seconds until it returns <code>approved</code> with a <code>token</code> (once only), <code>denied</code> or <code>expired</code>.</p>
<p>Or it signs in with <code>POST /api/login</code> and the body <code>{"pin":"12345678","name":"Tab5"}</code>, with the header <code>X-Paddy: 1</code>. The answer holds a <code>token</code>. Send it as <code>Authorization: Bearer &lt;token&gt;</code> on every call, and keep it in the device's flash.</p>
<p>The server announces itself with multicast DNS as <code>_paddy._tcp</code>, with the web port in the SRV record, so a client on the same network can find it without an address. Use <code>--no-mdns</code> to turn that off.</p>
""")

P['using-paddy'] = ('Using Paddy', """
<h1>Using Paddy</h1>
<p class="lead">Every screen has big buttons, and the dangerous ones ask before they act.</p>
<figure><img src="img/home.jpg" alt="Home screen during a print"><figcaption>Home during a print. Tap the camera picture for a full-screen view.</figcaption></figure>
<h2>Home</h2>
<ul>
<li>The ring shows how far along the print is. Next to it are the job name and the time left.</li>
<li>Tap the camera picture for the live camera. Tap a temperature for the controls.</li>
<li>The bulb turns the printer's light on or off. It is lit when the light is on. The gear opens settings.</li>
<li><b>Pause</b> and <b>Stop</b> are on the left. <b>Details</b> is on the right, far from Stop.</li>
</ul>
<h2>Help for beginners</h2>
<p>Paddy shows the next step on the front page. When the printer is ready it says so in one line, and one big button names what to do: pick something to print, add a file, load filament, close the door, or see what to check. Under it a row of checks says whether the printer is connected, which filament is loaded, whether the door is closed and whether a notice is waiting. A check that is not fine says so, and tapping it opens a short moving card that shows how to fix it.</p>
<p>Every screen has a <b>?</b> button in the top right corner, and so does every pop-up. It opens a short moving lesson about that screen: what it is, how to read each number and color, and what to do and when. For example, on Filaments it explains what the percent left means and when to change a spool.</p>
<p>While you print, a step bar shows where you are (Pick, Check, Start, Watch, Done, Remove, Clear) with one sentence on what to do and why. A small tip appears when something is new or wrong, for a few seconds, and goes away for good once you have done the thing it teaches. <b>Settings</b>, then <b>Help</b>, lists every lesson. The first time you open Paddy it offers a two minute tour you can skip.</p>
<h2>Stopping a print</h2>
<p>Tap <b>Stop</b>, then press and hold <b>Hold to stop</b> until it fills. A quick tap does nothing. Pause asks you to confirm first.</p>
<h2>Screen colors</h2>
<p>A soft glow behind the screen changes with the printer's state: blue while printing, amber when paused or low on filament, red for a runout, green when done. The progress ring slides to each new value and pulses gently while printing. You can turn the glow, or all animation, off in <b>Settings, Display</b>. Animation also turns off by itself on devices set to reduce motion. Use that on an old tablet that feels slow.</p>
<h2>Controls</h2>
<figure><img src="img/controls.jpg" alt="Controls screen with nozzle and bed temperatures, fan slider and speed buttons"><figcaption>Change values, then tap <b>Apply update</b>. Nothing is sent until you do.</figcaption></figure>
<p>Use <b>PLA</b> or <b>PETG</b> for quick temperature presets. <b>Cooldown</b> turns the heaters off and asks first if a print is running.</p>
<h2>Filaments</h2>
<figure><img src="img/filaments.jpg" alt="Filaments screen showing four AMS slots with colors and percent left"><figcaption>Each slot shows its color, type and how much is left. Low spools get a badge.</figcaption></figure>
<h2>Printer messages in plain words</h2>
<p>When the printer reports a problem, Paddy shows Bambu Lab's own message in plain English with the code underneath, so you can search for it. A runout or a stop shows as a full-screen card with Resume and Cancel. Smaller notices, such as an AMS fan being blocked, show as a yellow <b>notice</b> button at the top of the Home screen. Tap it to read them all.</p>
<h2>Plate cooling and finish times</h2>
<p>When a print ends, the screen says how long until the plate is cool enough to take it off, and tells you when it is. Paddy learns from your last prints how much longer than the printer's estimate they usually take, and uses that for "Done at" once it has seen 3 prints. If the printer has not reported for more than 45 seconds during a print, the top of the Home screen says how long ago it last did.</p>
<h2>Activity and photos</h2>
<p><b>Settings, Activity</b> lists who paused, stopped or changed something, by the name of the screen they used. <b>Photos</b> shows a picture the camera took when a print finished, failed or ran out of filament (on printers whose camera Paddy supports). It keeps the last 60.</p>
<h2>Clean screen</h2>
<p><b>Settings, Clean screen</b> turns touch off for 30 seconds so you can wipe the display without pressing anything.</p>
<h2>Move and extrude</h2>
<p>Open <b>Settings, Move & extrude</b> (or tap <b>Move</b> on the Home screen when idle). Pick a step of 1, 10 or 50 mm, then tap an arrow. The center button homes all axes. <b>Extrude</b> and <b>Retract</b> move filament by the same step. Moving is only allowed when the printer is idle, and the nozzle must be at least 170 degrees to extrude. Moving down toward the bed and homing both ask first.</p>
<h2>History and maintenance</h2>
<p><b>Settings, History</b> lists your last prints with how long they took and whether they finished, plus your total print hours and success rate. <b>Maintenance</b> counts print hours since you last did each job (cleaning the rods, lubricating the lead screws and so on) and marks what is due. Tap <b>Done</b> after you do one. The intervals are suggestions: check Bambu's maintenance guide.</p>
<h2>The screen saver</h2>
<p>After the screen sits untouched (5 minutes by default) Paddy dims the screen and shows a big clock that moves to a new spot every 30 to 60 seconds, with "Tap to wake" under it. While a print runs, the print's progress shows too. After the <b>Screen off after</b> delay (30 minutes by default, or Never) the screen goes black. A touch only wakes the screen. It does not press a button.</p>
<p>The saver starts after the delay in every state: with a notice or a question up, on the done or failed screen, and when the printer is offline. Only the live camera during a print holds it off, because someone is watching. A touch wakes it.</p>
<h2>Notices close themselves</h2>
<p>A message that needs no answer closes on its own, and a thin bar along the bottom edge shrinks with "Closes in 20 s" on it. A toast closes after 6 seconds, the "Want alerts about this print?" question after a minute, the done screen after a minute (it goes back to Ready), and the stop and confirm sheets after 30 seconds. A touch starts the count again. The question about the plate, a failed print and a runout wait for you: they never close alone, though the screen may still dim over them.</p>
<p>While a print is running or something needs you, the screen never goes black. A runout, a failed print, an open door or the "is the plate clear?" question wakes it by itself. Set the delays and the saver brightness in <b>Settings, Display</b>.</p>
<div class="note">Why it moves: a screen that shows one picture for hours can keep a faint ghost of it. The Tab5 and most tablets have LCD screens, which recover. An OLED phone can wear for good, so keep the saver on if you leave one on a stand.</div>
<h2>Sounds</h2>
<p>Paddy plays a different short tone for each event: a print started, finished, failed, paused, ran out of filament or is running low, the first layer and nearly done, the plate is cool, the printer went offline or came back, the door opened, a question for you, a screen was approved or refused, a wrong PIN, and a new printer firmware. In <b>Settings, Sounds and units</b> choose <b>Off</b> (mute), <b>Alerts</b> or <b>All taps</b>, and a volume of Low, Mid or High. Quiet hours keep only the error tones (failed, runout, door, a refused command).</p>
<h2>The light button</h2>
<p>The home screen has a <b>Light</b> button. One tap turns the printer's chamber light on or off, and it shows which.</p>
<h2>A print that failed</h2>
<p>A failed print gets its own screen with the printer's message and code. Tap <b>Dismiss</b> and it stays gone until the next print.</p>
<h2>Themes</h2>
<p>In <b>Settings, Display</b>, choose Dark (the default), Light, or Auto, which follows your device.</p>
<h2>What is not here yet</h2>
<p>Loading and unloading filament is not built yet. You can start prints from Paddy (see Print), though that part has not been tried on a real printer yet.</p>
""")

P['troubleshooting'] = ('Troubleshooting', """
<h1>Troubleshooting</h1>
<p class="lead">Find what you see, then follow the fix.</p>
<h2>"Printer offline"</h2>
<p>The Paddy server is fine but can't talk to the printer. The screen shows when it last heard from it, and it keeps trying by itself, so it comes back as soon as the printer does. Check, in order:</p>
<ol>
<li>The printer is on and shows as connected to your Wi-Fi.</li>
<li>The IP address in Paddy's settings is right. Routers sometimes give the printer a new one. Set a fixed address in your router.</li>
<li>LAN Only Mode and Developer Mode are both on.</li>
<li>The machine running Paddy is on the same network as the printer.</li>
</ol>
<h2>"Wrong access code"</h2>
<p>The screen and the server log both say this. The code is wrong. Read it again from the printer's screen. It can change, for example after you turn LAN Only Mode off and on. Update <code>PADDY_ACCESS_CODE</code> and restart Paddy.</p>
<h2>"Camera not available"</h2>
<p>Either your printer model's camera isn't supported yet (X1 and H2 cameras use a different method), or the printer is already showing the camera to its limit of viewers. Close Bambu Studio's camera view and other apps that show it, then reload Paddy. Paddy itself uses only one viewer, however many screens are open.</p>
<h2>"Paddy is offline"</h2>
<p>This screen can't reach the Paddy server (the printer may be fine). It keeps trying and comes back by itself. Open the same address on a computer. If that works, check that the device is on the same network. On the machine running Paddy, check that it is running: <code>systemctl status paddy</code>.</p>
<h2>There is no Install button on Android</h2>
<p>Chrome only offers the full install over https. Use <a href="remote-access.html">Tailscale</a> or add a certificate. On iPhone and iPad, use Share, then Add to Home Screen. That works on plain http.</p>
<h2>The screen goes to sleep</h2>
<p>Keeping the screen awake only works over https. Otherwise set the device to never sleep in its own settings.</p>
<h2>Numbers look wrong after a firmware update</h2>
<p>Printers sometimes change how they report data. Please <a href="https://github.com/JesseWebDotCom/paddy/issues">open an issue</a> with your model and firmware version. That's the kind of change Paddy is built to handle.</p>
<h2>Still need help?</h2>
<p>Open an issue on <a href="https://github.com/JesseWebDotCom/paddy/issues">GitHub</a>. Say your printer model, firmware version and what you saw. Leave out your access code.</p>
""")

P['printers'] = ('Printers', """
<h1>Printers</h1>
<p class="lead">Paddy was built and is being tested on the P1S first. Other Bambu Lab models are in its table, but they have not been tested.</p>
<table><tr><th>Printer</th><th>Status</th><th>Camera</th><th>Notes</th></tr>
<tr><td>P1S</td><td>First target</td><td>Yes</td><td>One light. No chamber sensor or door sensor.</td></tr>
<tr><td>P1P</td><td>Untested</td><td>Yes</td><td></td></tr>
<tr><td>A1, A1 mini</td><td>Untested</td><td>Yes</td><td></td></tr>
<tr><td>X1 Carbon, X1E</td><td>Untested</td><td>Not yet</td><td>Uses a different camera method. Chamber and door shown.</td></tr>
<tr><td>H2D</td><td>Untested</td><td>Not yet</td><td>Two nozzles are not shown yet.</td></tr>
</table>
<p>Set your model with <code>PADDY_MODEL</code>. Does your printer work? Tell us in an <a href="https://github.com/JesseWebDotCom/paddy/issues">issue</a>, so it can move out of Untested.</p>
""")

P['faq'] = ('FAQ', """
<h1>FAQ</h1>
<h2>Does Paddy send my data anywhere?</h2>
<p>Paddy is built so that it talks only to your printer and to the devices you open it on. It has no cloud account, no analytics and no web fonts or scripts from other sites.</p>
<h2>Will a firmware update break it?</h2>
<p>It's designed to survive them. Paddy uses the printer's local Developer Mode connection, not the cloud or Bambu's apps. Printers can still change what they report, so a future update could need a fix in Paddy.</p>
<h2>Do I lose anything by using LAN Only Mode?</h2>
<p>Yes. Cloud features, such as printing from the Bambu Handy app away from home, stop while it is on. Bambu Studio on your home network still works. Use <a href="remote-access.html">Tailscale</a> to reach Paddy away from home.</p>
<h2>Is it safe to leave on the network?</h2>
<p>Every screen must sign in with a PIN before it can see or control anything, and you can remove a lost screen. Still keep Paddy on your home network or a private network like Tailscale, and do not expose it to the internet. Details are on the <a href="security.html">Security</a> page.</p>
<h2>Can it start a print?</h2>
<p>Not yet. Start prints from your slicer.</p>
<h2>What does it cost?</h2>
<p>Nothing. It is free and open source under the MIT license.</p>
<h2>Who makes it?</h2>
<p>Paddy is an independent project. It is unofficial and is not affiliated with or endorsed by Bambu Lab. "Bambu Lab" is a trademark of its owner. Paddy uses no Bambu Lab logos.</p>
""")

os.makedirs(os.path.join(OUT, 'img'), exist_ok=True)
import shutil
ROOT = os.path.join(os.path.dirname(__file__), '..')
for src, dst in (('web/icons/mascot.png', 'img/mascot.png'), ('web/icons/favicon-32.png', 'img/favicon-32.png'), ('web/icons/favicon-16.png', 'img/favicon-16.png'), ('brand/paddy-og-1280x640.png', 'img/og.png')):
    if os.path.abspath(os.path.join(ROOT, src)) != os.path.abspath(os.path.join(OUT, dst)):
        shutil.copy(os.path.join(ROOT, src), os.path.join(OUT, dst))
shutil.copy(os.path.join(ROOT, 'web/icons/icon-192.png'), os.path.join(OUT, 'img/icon.png'))
open(os.path.join(OUT, 'style.css'), 'w').write(CSS.strip() + '\n')
open(os.path.join(OUT, '.nojekyll'), 'w').write('')
for slug, (title, body) in P.items():
    open(os.path.join(OUT, slug + '.html'), 'w').write(page(slug, title, body.strip()) + '\n')
print('wrote', len(P), 'pages')
