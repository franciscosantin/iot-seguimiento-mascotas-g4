# NextJS Web App - Seguimiento de Mascotas IOT

<!-- BEGIN:nextjs-agent-rules -->

## This is NOT the Next.js you know

This version has breaking changes — APIs, conventions, and file structure may all differ from your training data. Read the relevant guide in `node_modules/next/dist/docs/` (resolved from this file's directory; in monorepos the `next` package may not be visible from the repo root) before writing any code. Heed deprecation notices.

This block is written and re-added by `next dev` — verify at `node_modules/next/dist/server/lib/generate-agent-files.js`. Removing it from a diff only re-creates the uncommitted change; committing it with your work keeps the tree clean.

<!-- END:nextjs-agent-rules -->

## Architecture

The NextJS application interacts with two external components:

- **NestJS backend**, through the agreed upon interface.
- **Ovenbird Cloud**, through its provided SDK.

The application architecture consists of three layers:

### 1. Presentation Layer

Responsible for the user interface, including both client and server components.

This layer should be kept as simple as possible. It should focus on rendering UI and handling user interactions, delegating business operations to the Business Logic layer.

### 2. Business Logic Layer

Contains the core business logic, including entities, repositories, and related abstractions.

This should be the most stable layer in the architecture, remaining independent of the more volatile Presentation and Data Logic layers.

It must not depend on Next.js, NestJS, Ovenbird Cloud, or infrastructure-specific implementations.

### 3. Data Logic Layer

Responsible for handling data persistence and communication with external systems, including:

- `localStorage`
- Cookies
- Ovenbird Cloud SDK
- NestJS API

This layer implements the data access mechanisms required by the Business Logic layer.

### Layer Dependencies

Both the Presentation and Data Logic layers depend on the Business Logic layer. The Business Logic layer must remain independent of both.

The dependency structure is:

- Presentation → Business Logic
- Data Logic → Business Logic
- Business Logic → No other application layer

### Required Tools and Packages

The following tools and packages are mandatory and must be used where applicable:

- **Formik** – Form state management and handling.
- **Zod** – Schema definition and data validation.
- **TanStack Query** – Server state management, data fetching, caching, and synchronization.
