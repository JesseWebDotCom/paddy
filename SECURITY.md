# Security

Paddy runs on your home network and talks to your printer with its access code. We take that seriously.

## Report a problem privately

Please don't open a public issue for a security problem. Use GitHub's private report instead: open the **Security** tab of this repository and choose **Report a vulnerability**. Tell us what you found, which version you ran, and the steps to see it.

We read every report. We will tell you what we found and when a fix is out. We don't promise a date before we know the size of the fix.

## What Paddy protects

- Every screen signs in with a PIN before it can see or control the printer. A lost screen can be removed from the list.
- Wrong PINs lock the sign-in for a while.
- The printer's access code is stored on the machine that runs Paddy. It is never sent to any other service and never shown on a screen.
- Paddy sends nothing to the internet by itself. The only outside calls are the ones you turn on: phone alerts through an ntfy address or webhook you choose, and model sites you open yourself.

## What we ask of you

- Keep the machine that runs Paddy on your home network. Don't forward its port to the internet. To reach it away from home, use Tailscale or `--https` (see the Security page in the docs).
- Keep your data folder private. It holds the access code and the list of signed-in screens.

## Supported versions

Paddy is pre-1.0. We fix security problems in the newest release only.
