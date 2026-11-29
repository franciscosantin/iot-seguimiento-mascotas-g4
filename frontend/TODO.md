# TODO

- [x] Replace `localStorage` JWT storage with an httpOnly cookie. Done with the BFF in `app/api/v1/[...path]/route.ts`; the browser only receives a session DTO without `accessToken`.
- [x] Install `@ovenbird/react` and check its React 18 requirement against this app's React 19 before adding the map. Installed from the cátedra tarball with `npm install --legacy-peer-deps --allow-remote=all <tarball-url>`; npm needs both flags (React 18 peer declaration + npm 12 remote-package policy). The bundle only uses hooks and `createRoot`, so it builds and type-checks with React 19.
- [ ] Register the frontend origins in the Ovenbird project's `allowedOrigins` so the SDK works in the browser.

## Docs-derived frontend weak points

Numbered so the next item can be chosen as usual.

1. [ ] **Frontend documentation is effectively missing.**
   - `frontend/README.md` is still `create-next-app` boilerplate; the root `README.md` has no frontend section (run commands, env vars, fake mode, BFF/auth decision, architecture).
   - Verify: consigna §8 checklist is covered for the frontend — variant/architecture, run commands, env vars without real values, design decisions and NFR justification. Keep one README as the entry point.

2. [x] **Documented Ovenbird React setup is not followed.** Added `transpilePackages: ["@ovenbird/react"]` in `next.config.ts` and documented the React 19 exception in `frontend/README.md`. React was not downgraded: this Next 16 App Router project is scaffolded on 19.3.0 and the SDK parts in use were previously smoke-tested against a virtual device.
   - Verification context: `npm run build` compiles the SDK-backed map; `npm run build:fake` also passes; `/dashboard/mapa` responds 200 on the running dev server. A fresh browser smoke with real Ovenbird credentials was not repeated in this environment.

3. [x] **Fake mode is not reproducible.** `start:fake` now runs `build:fake` before `next start`, because Next freezes `NEXT_PUBLIC_*` at build time (see `node_modules/next/dist/docs/01-app/02-guides/environment-variables.md`); setting the variable on `next start` alone had no effect. `FakeFindMeRepository.send()` resolves the pet's linked `deviceId` from `fakePets` instead of inventing `fake-device-<petId>`, and returns `pet-not-found`/`pet-without-device` like the backend's `PET_WITHOUT_DEVICE`.
   - Verification context: `test/fake-mode-fixtures.test.mts` checks that commands target a real fixture device, that status reads keep that id, and that a pairing code exposes exactly one free fixture device. `npm test`, lint, typecheck and both builds pass.

4. [x] **Raw SDK error text reaches the map UI.** Fixed with `deviceStatusErrorMessage()` in `lib/error-message.ts`; `DeviceStatusCard` renders generic upstream copy instead of the SDK's `Error.message`. `test/error-message.test.mts` asserts that representative SDK details never appear in the copy.
   - Verification context: `status.error.message` (`Ovenbird 403`, `stream 401`, network errors) is replaced by "No pudimos completar la solicitud. Intentá de nuevo en unos instantes."; no component-render test was added because no React test renderer is installed.

5. [x] **No diagnostics on the Next.js/BFF side.** Added `lib/server/observability.ts` with request-id resolution, static route labels and allowlisted JSON logs; the BFF logs only failed responses (4xx/5xx) and echoes `x-request-id`. `instrumentation.ts` logs escaped server errors via `onRequestError`. No backend changes or extra backend calls.
   - Verification context: `test/bff-observability.test.mts` covers id validation, dynamic-segment masking, field allowlists and secret redaction; `npm test`, `npm run lint`, `npx tsc --noEmit`, `npm run build` and `npm run build:fake` pass.

6. [ ] **Frontend automated coverage is too thin.** Added unit tests for calendar dates, every error kind, `apiFetch` BFF failure mapping, DTO/mapper translation and fake-mode fixture consistency; `npm test` now runs 25 cases.
   - Still pending: a BFF route-contract/E2E smoke, component error/retry states and a documented full-system verification mode.
   - Verify: original goal remains — `npm test` covers BFF failure mapping and at least the map/token retry + variant-hidden states, or a reproducible script exercises the same path end to end.

7. [ ] **Presentation contracts sit next to business ports.**
   - `lib/ports/pet-map.port.ts` imports React `ComponentType`/`ReactNode`, making the Business Logic boundary look dependent on presentation.
   - Verify: the map contract lives in a presentation-facing location (or is clearly documented as such); grep confirms `lib/use-cases/**` and repository ports import only `@/lib/entities` and framework-free types.
