---
group: Use Paddy
order: 140
type: how-to
audience: user
---
# Away from home

Paddy works on your home network. To check a print from outside your house, reach Paddy through a private network such as Tailscale. It takes about 10 minutes.

> [!NOTE]
> **Keep it private.** Paddy asks for a PIN, but it controls a real machine. Don't put it on the open internet. Use a private network like this one. See [Security](security.md).

## What you need

- The Paddy server running at home.
- A free [Tailscale](https://tailscale.com/) account, and the Tailscale app on your phone.

## With Tailscale

1. Install [Tailscale](https://tailscale.com/download) on the machine running Paddy and on your phone. Sign in to the same account on both.
2. On the machine running Paddy, publish it over https inside your private network: 
   ```
   tailscale serve --bg 8080
   ```
3. Open the address Tailscale prints (it ends in `.ts.net`) on your phone.

You'll know it worked when the page loads away from your home Wi-Fi. This address uses https, so you can also install Paddy as an app on Android and keep the screen awake.

Check Tailscale's own [Serve documentation](https://tailscale.com/kb/1242/tailscale-serve) if the command differs on your version.

## Still need help?

If the page doesn't load away from home, open an [issue](https://github.com/JesseWebDotCom/paddy/issues). Say what Tailscale shows for the machine running Paddy.
