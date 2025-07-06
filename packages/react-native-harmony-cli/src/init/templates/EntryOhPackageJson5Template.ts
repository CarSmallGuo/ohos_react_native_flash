import mustache from 'mustache';

const TEMPLATE = `
{
  "license": "ISC",
  "devDependencies": {},
  "name": "entry",
  "description": "example description",
  "version": "1.0.0",
  "dependencies": {
    "@rnoh/react-native-openharmony": "file:../../node_modules/{{{rnohNpmPackageName}}}/react_native_openharmony.har",
  }
}

`;

export class EntryOhPackageJson5Template {
  constructor(private rnohNpmPackageName: string) {}

  build(): string {
    return mustache.render(TEMPLATE.trimStart(), {
      rnohNpmPackageName: this.rnohNpmPackageName,
    });
  }
}
