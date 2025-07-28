## Target Audience

RNOH 61 Interop Package Maintainers.

## About This Project
This is an internal project for testing `react-native-harmony-61-interop` package. `rnoh-entry` project can be moved to `legacy-rn61-project`. In our monorepo setup, `rnoh-entry` nested inside `legacy-rn61-project` generate issues with react-native CLI so for our internal purposes it's better to keep those projects side by side.

`legacy-rn61-project` isn't a part of the monorepo because symlinks wasn't supported in that version of RN. That project was created with react-native-community/cli v3.