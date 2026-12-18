# Contributing to GHWoR: Ultimate Edition

Thank you for wanting to make the game better! 🤘 Fixes, new features, mods and documentation are all welcome.

## 💬 Before you start

- Say hello on [Discord](https://discord.gg/XQtM5TmNs8) or open an [issue](https://github.com/ElGuslml/GHWoR-Ultimate-Edition/issues)
  to tell what you want to work on: someone may already be on it.
- Open a **draft pull request** early, so that two people don't change the same files.

## 🔧 Pull requests

- **Base them on `dev`.** `main` holds releases only, and `feat/<topic>` branches are work in progress that may be
  rewritten.
- **Keep new options off by default:** a new setting leaves the game as it was, and its default goes in
  `src/startup.cpp`.
- **A new feature's hooks go in a file of their own**, `hooks/<topic>.toml`, listed in `ghwor_functions.toml`'s
  `includes`.
- **Bring a short note**, `docs/technical/<topic>.md`: the symptom or the feature, the cause, the fix, and how to turn it off.
- **Say what you tested** in the description: your hardware, your settings, the game's log, and what you did not try.

The full workflow (branches, submodules, numbering, what to run after a codegen) is in
[docs/technical/development.md](docs/technical/development.md#contributing-branches-and-pull-requests), with how to build the game.

## 🧩 Mods

A mod pack is a `.zip` or a folder of files the game reads in place of its own, added in the launcher's
**Customize → Packs** ([making mods](docs/guide/making-mods.md)).

**Share your own work only:** charts, pictures, settings, tools. Never share files of Guitar Hero: Warriors of Rock or
of the other Guitar Hero games, or links to them.

## 📜 License and credit

By contributing, you agree that your contribution is released under the project's [MIT license](LICENSE), and you
are credited in the README's **Thanks**.

**Using this work in another project?** You're welcome to: that is what open source is for. The MIT license asks you
to keep the copyright notice and the license text with any copy or substantial portion of the code. Beyond that, we
kindly ask you to:

- credit **GHWoR: Ultimate Edition** and its contributors where your users can see it (your README or your credits),
  with a link to <https://github.com/ElGuslml/GHWoR-Ultimate-Edition>;
- say which parts you took, so the people who did that work are recognized too.

A lot of people put many hours into this project. A line of credit costs nothing and means a lot. 🧡
