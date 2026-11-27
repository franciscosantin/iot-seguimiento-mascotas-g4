# TODO

- [x] Replace `localStorage` JWT storage with an httpOnly cookie. Done with the BFF in `app/api/v1/[...path]/route.ts`; the browser only receives a session DTO without `accessToken`.
- [x] Install `@ovenbird/react` and check its React 18 requirement against this app's React 19 before adding the map. Installed from the cátedra tarball with `npm install --legacy-peer-deps --allow-remote=all <tarball-url>`; npm needs both flags (React 18 peer declaration + npm 12 remote-package policy). The bundle only uses hooks and `createRoot`, so it builds and type-checks with React 19.
- [ ] Register the frontend origins in the Ovenbird project's `allowedOrigins` so the SDK works in the browser.
