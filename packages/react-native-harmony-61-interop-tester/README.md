## Target Audience

RNOH 61 Interop Package Maintainers.

## About This Project
This is an internal project for testing `react-native-harmony-61-interop` package. `rnoh-entry` project can be moved to `legacy-rn61-project`. In our monorepo setup, `rnoh-entry` nested inside `legacy-rn61-project` generate issues with react-native CLI so for our internal purposes it's better to keep those projects side by side.

`legacy-rn61-project` isn't a part of the monorepo because symlinks wasn't supported in that version of RN. That project was created with react-native-community/cli v3.

## How to run this project?

### OpenHarmony
Similarly to the RNOH tester. Read [project-setup.md](../../docs/rnoh-maintainers/project-setup.md). 

### Android
To run the legacy project on Android you need older environment that is older node.js and Android dependencies. You can use `asdf` to manage your node.js. `asdf` switches node version depending on the configuration in active `.tool-versions`.
