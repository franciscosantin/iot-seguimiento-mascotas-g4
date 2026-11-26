# TODO

- [ ] Replace `localStorage` JWT storage with an httpOnly cookie (see `lib/token-storage.ts`). The current storage is temporary and readable by any script on the page.
- [ ] Install `@ovenbird/react` and check its React 18 requirement against this app's React 19 before adding the map.
- [ ] Register the frontend origins in the Ovenbird project's `allowedOrigins` so the SDK works in the browser.
