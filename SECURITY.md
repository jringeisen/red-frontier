# Security

Red Frontier is a hobby game, but reports of security problems are welcome and taken seriously.

## Reporting a problem

Please report privately rather than opening a public issue:

- Use GitHub's **"Report a vulnerability"** button under the repository's **Security** tab
  (this opens a private advisory only the maintainer can see), or
- email the maintainer through their GitHub profile.

Include what you found, how to reproduce it, and the version (shown in the game's main menu).
You will usually get a reply within a week.

## What is in scope

- The game client and its save files.
- The peer-to-peer match protocol (a host and guests exchange orders over the network; a match is
  not encrypted or authenticated, so anyone who can reach the host's port can join the lobby).
- The macOS auto-updater (Sparkle), the signing and the release process.

## Good to know

- A shared match trusts no order a guest sends: the host decides who gave each order from the
  connection it came on, limits the kinds of orders and how many per turn, and every player's
  simulation checks the others' against its own.
- Save files are checked against a digest and validated before they are loaded.
- Updates are delivered only over HTTPS and must carry a signature made with a key that is not in
  this repository; the public half is built into the app.
