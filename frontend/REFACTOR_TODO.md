# Frontend review backlog

Source: architecture/requirements review. Each numbered item is meant to be **one small plan → implement → review iteration**. Pick by number.

`TODO.md` keeps its original scope; this file is new and independent.

## P0 — Dependency flow / DIP

- [x] **1. App-owned error kinds; remove backend vocabulary from UI.**
  - `AppError` with semantic kinds lives in `lib/entities.ts`; RFC 9457 `status`/`code` are translated once in `lib/mappers.ts` (`toAppError`), called by `lib/http-client.ts`.
  - All user-facing copy is centralized in `lib/error-message.ts`; the old `auth-error.ts`/`find-me-error.ts` helpers were folded into it. Fake repositories now throw `AppError` directly, and the BFF keeps its problem machinery server-only.
  - Verify: no `ApiError`, HTTP status or backend code string in the UI screens; 401 redirect and copy still work.

- [x] **2. Add real use cases to the Business Logic layer.**
  - Plain functions/classes in `lib/use-cases/` that receive repository ports as arguments (auth, pets, devices, capabilities, find-me, embed-token). No React, Next.js, DTOs, `fetch` or SDK imports.
  - Hooks call use cases instead of calling repositories directly.
  - Verify: `lib/use-cases/**` imports only `lib/entities` and repository port types.

- [x] **3. Replace the service locator with injection.**
  - Keep `lib/container.ts` as the single composition root that builds use cases with adapters; expose them through a React context provider in `app/providers.tsx`; hooks read from that context.
  - Verify: no `lib/container` import under `app/**` or `lib/hooks/**`; a use case can be constructed with fake ports in isolation.

- [ ] **4. Fix the Ovenbird boundary.**
  - `lib/ports/pet-map.port.ts:1,19-26` exports React component types — move/replace as a presentation-facing contract, not a "business" port.
  - Map SDK status into the app-owned `DeviceStatus` entity (`lib/entities.ts:55-61`) inside `lib/adapters/ovenbird/ovenbird-pet-map.adapter.tsx:47-58` so real and fake adapters expose the same shape.
  - Verify: no React import in the framework-free layer; `getToken` and adapter selection are not assembled in `app/dashboard/mapa/map-panel.tsx`.

## P1 — Contract compliance / UX

- [x] **5. Honor pagination in the pets UI.**
  - `lib/hooks/use-pets.ts:13-18` calls `list()` with no args; `app/dashboard/pets/page.tsx:29` ignores `meta`. Add page/limit state and controls.
  - Verify: pets beyond the first 20 are reachable.

- [x] **6. Validate wire DTOs at the boundary.**
  - `lib/http-client.ts:46` casts `payload as TDto`; `lib/mappers.ts:29-35` calls `new Date(value)`. Add Zod parsing for response bodies before mapping.
  - Verify: malformed date/shape from a foreign backend produces a visible error, not `Invalid Date`.

- [x] **7. Support `NEXT_PUBLIC_API_URL` as specified.**
  - `docs/ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md:157,281` says only that variable should change; this app reads `BACKEND_URL` (`.env.example:2`). Add compatibility/alias and document it.
  - Verify: changing only `NEXT_PUBLIC_API_URL` targets another group's backend.

- [x] **8. Make FindMe polling resilient.**
  - `lib/hooks/use-find-me.ts:37-44`: `retry: false`, no backoff on 429/502/503, no stop at `expiresAt`; `find-me-panel.tsx:29` shows raw `detail`. Add backoff/terminal handling and map `detail` values.
  - Verify: a transient upstream error does not freeze the progress UI; terminal states stop polling.

- [x] **9. Show map token errors.**
  - `map-panel.tsx:63` can reject (401, `NO_LINKED_DEVICES`, BFF 502) but `:105-107` has no fallback. Add visible error + retry around `TelemetryProvider`.
  - Verify: token failure renders a retry, not a blank map.

- [x] **10. Remove the dashboard guard dead-end.**
  - `app/dashboard/layout.tsx:24-36` hides children for any non-401 error with no retry; `:59-64` swallows logout errors in `finally`.
  - Verify: non-401 failure shows a retry; logout failure is visible.

- [ ] **11. Replace `frontend/README.md` with the required doc.**
  - Still create-next-app boilerplate. Add variant description, architecture diagram, run commands, env vars without real values, design decisions and NFR justification (`TP_FINAL_CONSIGNA_v1.4.md:167-173`).
  - Verify: checklist from the consigna is covered.

## P2 — Consistency / quality

- [ ] **12. Consolidate fake mode.**
  - Duplicated switch (`lib/container.ts:21`, `lib/map-adapter.ts:14`); `start:fake` cannot switch an already-built bundle (`.env.example:7-8`); `fake-find-me.repository.ts:15` emits `fake-device-<petId>` while `fake-store.ts:20` uses `fake-device-1`.
  - Verify: one switch, working scripts, consistent fixture IDs.

- [ ] **13. Consolidate ports and duplicated types.**
  - Ports split between `lib/repositories/*.repository.ts` and `lib/ports/`; `DeviceListDto` local to `http-device.repository.ts:10-13`; `TokenType`/`Species` duplicated in `entities.ts:3-4` and `dto.ts:3-4`.
  - Verify: one location per concept.

- [ ] **14. Automated tests for critical flows.**
  - Deferred by request; kept here because it remains an explicit consigna requirement (`:87`). Verify with a login → pets → pairing → map → variant-hidden smoke script.

## External blockers (not fixable in this frontend alone)

- [ ] **E1. Backend route coverage.** UI calls pairing/devices/link/embed-token and both FindMe routes, but the local backend only implements auth/pets/capabilities (`README.md:7,63-76`) while advertising `find-and-guide`. Implement the routes or stop advertising the variant.
- [ ] **E2. Ovenbird `allowedOrigins`.** Register `http://localhost:3000`, `http://localhost:3001` and deployed URLs (`TODO.md:5`, `ESPECIFICACION_INTEROPERABILIDAD_COMPLETA.md:158`), otherwise browser SDK calls fail.

## Already correct — do not regress

- httpOnly-cookie session; no JWT in browser JS; BFF owns the backend URL (`NEXT_PUBLIC_API_URL` per spec, `BACKEND_URL` fallback) and `fetch`.
- App-owned entities and DTOs with pure mappers; repository ports with real/fake adapters.
- Capabilities `404 → variants: []` gating; FindMe hidden when absent.
- Ovenbird SDK confined to one adapter; no direct Ovenbird REST from the browser.
- Formik + Zod + TanStack Query used as mandated; visible loading/error states; responsive layouts.
