# TODO

- [x] Replace `localStorage` JWT storage with an httpOnly cookie. Done with the BFF in `app/api/v1/[...path]/route.ts`; the browser only receives a session DTO without `accessToken`.
- [x] Install `@ovenbird/react` and check its React 18 requirement against this app's React 19 before adding the map. Installed from the cátedra tarball with `npm install --legacy-peer-deps --allow-remote=all <tarball-url>`; npm needs both flags (React 18 peer declaration + npm 12 remote-package policy). The bundle only uses hooks and `createRoot`, so it builds and type-checks with React 19.
- [ ] Register the frontend origins in the Ovenbird project's `allowedOrigins` so the SDK works in the browser.

## Docs-derived frontend weak points

Numbered so the next item can be chosen as usual.

1. [ ] **Frontend documentation is effectively missing.**
   - `frontend/README.md` is still `create-next-app` boilerplate; the root `README.md` has no frontend section (run commands, env vars, fake mode, BFF/auth decision, architecture).
   - Verify: consigna §8 checklist is covered for the frontend — variant/architecture, run commands, env vars without real values, design decisions and NFR justification. Keep one README as the entry point.

2. [ ] **Documented Ovenbird React setup is not followed.**
   - `docs/ovenbird-cloud-docs.md` says `@ovenbird/react` targets React 18 and should be in `transpilePackages`; this app uses React `19.3.0`, the SDK declares `react ^18` peers, and `next.config.ts` has no `transpilePackages`.
   - Verify: either align with the documented setup or explicitly justify the tested React 19 combination in the README; rebuild and re-smoke map/device status after the decision.

3. [ ] **Fake mode is not reproducible.**
   - `NEXT_PUBLIC_DATA_MODE` is read in both `lib/container.ts` and `lib/map-adapter.ts`; it is inlined at build time but `start:fake` does not rebuild. `fake-find-me.repository.ts` emits `fake-device-<petId>` while `fake-store.ts` and the fake map use `fake-device-1`/`fake-device-2`.
   - Verify: one switch, `start:fake` serves a fake-built bundle (or docs require `build:fake` first), and a fake FindMe command targets a real fixture device id.

4. [ ] **Raw SDK error text reaches the map UI.**
   - `lib/adapters/ovenbird/ovenbird-pet-map.adapter.tsx` renders `status.error.message` directly, bypassing `errorMessage`. Consigna §4 requires errors without internal details.
   - Verify: a forced `useDeviceStatus` error renders mapped Spanish copy only; add a test that asserts no SDK detail is displayed.

5. [ ] **No diagnostics on the Next.js/BFF side.**
   - `app/api/v1/[...path]/route.ts` logs nothing; upstream failures, auth-cookie rejection, Zod `invalid-response` and embed-token failures leave no trace. Consigna §4 asks for useful records without sensitive data.
   - Verify: server-only redacted logs with request/correlation id for failure paths; no cookie, Bearer, token, email or pet data in output; redaction test added to `npm test`.

6. [ ] **Frontend automated coverage is too thin.**
   - `test/critical-flows.test.mts` is a single fake-adapter smoke test. There is no BFF route contract test, no component error/retry test, and no automated run against the real backend + SDK.
   - Verify: `npm test` covers BFF failure mapping and at least the map/token retry + variant-hidden states, or a reproducible script exercises the same path end to end.

7. [ ] **Presentation contracts sit next to business ports.**
   - `lib/ports/pet-map.port.ts` imports React `ComponentType`/`ReactNode`, making the Business Logic boundary look dependent on presentation.
   - Verify: the map contract lives in a presentation-facing location (or is clearly documented as such); grep confirms `lib/use-cases/**` and repository ports import only `@/lib/entities` and framework-free types.
