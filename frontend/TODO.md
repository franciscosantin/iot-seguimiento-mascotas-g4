# TODO

- [x] Replace `localStorage` JWT storage with an httpOnly cookie. Done with the BFF in `app/api/v1/[...path]/route.ts`; the browser only receives a session DTO without `accessToken`.
- [ ] Install `@ovenbird/react` and check its React 18 requirement against this app's React 19 before adding the map.
- [ ] Register the frontend origins in the Ovenbird project's `allowedOrigins` so the SDK works in the browser.
