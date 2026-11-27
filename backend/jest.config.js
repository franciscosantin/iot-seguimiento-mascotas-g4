// Pruebas unitarias (`npm test`). El proyecto es ESM: Jest corre con
// `node --experimental-vm-modules` (ver los scripts de package.json).

/** @type {import('jest').Config} */
export default {
  testEnvironment: 'node',
  testRegex: '/src/.*\\.spec\\.ts$',
  extensionsToTreatAsEsm: ['.ts'],
  // Los imports relativos llevan `.js` (ESM); Jest tiene que encontrar el `.ts`.
  moduleNameMapper: { '^(\\.{1,2}/.*)\\.js$': '$1' },
  transform: { '^.+\\.ts$': ['ts-jest', { useESM: true }] },
  collectCoverageFrom: [
    'src/**/*.ts',
    '!src/**/*.spec.ts',
    '!src/generated/**',
    '!src/main.ts',
  ],
  coverageDirectory: 'coverage',
};
