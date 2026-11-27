import 'dotenv/config';
import { defineConfig } from 'prisma/config';

export default defineConfig({
  schema: 'prisma/schema.prisma',
  migrations: { path: 'prisma/migrations' },
  // `process.env` y no `env()`: así `prisma generate` funciona aunque todavía no exista `.env`.
  datasource: { url: process.env.DATABASE_URL! },
});
