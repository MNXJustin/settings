# Raye Settings

The settings app of Raye Linux: a start page of categories, a navigation
pane on the left, the page on the right, and changes that apply as you
make them. It answers for the settings of the whole desktop.

- `src/` the app (Qt 6, QML, Kirigami, KCMUtils)
- `src/qml/` the pages
- `data/layout.json` the categories and what goes in each
- `portal/` the device portal used by Developer Mode
- `tests/` the tests

## Build

    cmake -S . -B build -G Ninja && cmake --build build

## Test

    ctest --test-dir build --output-on-failure

To build the package: `dpkg-buildpackage -b -us -uc`.

## Packages and help

Package: `raye-settings`. The tag `raye-settings/<version>` marks the commit a version was built from; older versions may have none.
Every published file is also in [package-files](https://github.com/Raye-Linux/package-files/releases).

- Where everything is: [the map of Raye's repositories](https://github.com/Raye-Linux)
- Send a change: [CONTRIBUTING.md](CONTRIBUTING.md)
- Ask a question: `#development` on [Discord](https://discord.gg/rayelinux)
- Report a bug: [an issue here](https://github.com/Raye-Linux/settings/issues)

## License

GPL-3.0-or-later (`LICENSE`).

## Links

- Website: https://rayelinux.com
- Discord: https://discord.gg/rayelinux (questions, bug reports, news)
