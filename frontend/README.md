This is a [Next.js](https://nextjs.org) project bootstrapped with [`create-next-app`](https://nextjs.org/docs/app/api-reference/cli/create-next-app).

## Ovenbird React SDK compatibility

`docs/ovenbird-cloud-docs.md` describes `@ovenbird/react` 1.0.0 as a React 18 SDK and asks Next.js apps to declare it in `transpilePackages`; that is configured in `next.config.ts`.

This app keeps React and React DOM at `19.3.0` (the versions this Next.js 16 App Router project was scaffolded with). The SDK declares `react`/`react-dom` peers as `^18.0.0`, so npm reports an invalid peer and installation needs `--legacy-peer-deps` along with `--allow-remote=all` for the cátedra tarball. The parts we use (hooks, `createRoot`, `OvenbirdProvider`, `DeviceMap`, `useDeviceStatus`) were smoke-tested against an Ovenbird virtual device, and both production builds pass. React 19 is therefore a documented exception, not an accidental mismatch; if a future SDK release relies on React 18 internals, pin React 18 or replace the adapters in `lib/adapters/ovenbird/`.

## Architecture

`lib/` is split into three directories matching the dependency rule Presentation → Business Logic ← Data Logic:

- `lib/domain/` — Business Logic: entities, domain rules, ports and use cases. No Next.js, React, Ovenbird or Formik imports.
- `lib/infrastructure/` — Data Logic: HTTP client, wire DTOs and mappers, HTTP and fake repository adapters, Next-only BFF helpers, and the composition root (`container.ts`).
- `lib/presentation/` — UI-facing hooks, Formik/Zod validation, error copy, label formatting and the map adapters.

A **port** is an interface owned by the domain that declares what it needs from the outside without saying how it is done — for example `PetRepository` in `lib/domain/ports/repositories.ts`. Use cases depend only on those interfaces; the HTTP and fake repositories implement them. That is why fake mode can swap adapters without touching business logic. React-facing map contracts live in `lib/presentation/ports/pet-map.port.ts`, not in the domain ports.

The composition root is injected from `app/providers.tsx`, so presentation code never imports infrastructure. `test/layer-boundaries.test.mts` enforces both edges.

## Getting Started

First, run the development server:

```bash
npm run dev
# or
yarn dev
# or
pnpm dev
# or
bun dev
```

Open [http://localhost:3000](http://localhost:3000) with your browser to see the result.

You can start editing the page by modifying `app/page.tsx`. The page auto-updates as you edit the file.

This project uses [`next/font`](https://nextjs.org/docs/app/building-your-application/optimizing/fonts) to automatically optimize and load [Geist](https://vercel.com/font), a new font family for Vercel.

## Learn More

To learn more about Next.js, take a look at the following resources:

- [Next.js Documentation](https://nextjs.org/docs) - learn about Next.js features and API.
- [Learn Next.js](https://nextjs.org/learn) - an interactive Next.js tutorial.

You can check out [the Next.js GitHub repository](https://github.com/vercel/next.js) - your feedback and contributions are welcome!

## Deploy on Vercel

The easiest way to deploy your Next.js app is to use the [Vercel Platform](https://vercel.com/new?utm_medium=default-template&filter=next.js&utm_source=create-next-app&utm_campaign=create-next-app-readme) from the creators of Next.js.

Check out our [Next.js deployment documentation](https://nextjs.org/docs/app/building-your-application/deploying) for more details.
