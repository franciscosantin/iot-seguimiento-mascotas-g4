import type { AuthRepository } from "@/lib/repositories/auth.repository";
import { HttpAuthRepository } from "@/lib/repositories/http-auth.repository";
import { FakeAuthRepository } from "./repositories/fake-auth.repository";
import type { PetRepository } from "@/lib/repositories/pet.repository";
import { HttpPetRepository } from "@/lib/repositories/http-pet.repository";
import type { CapabilitiesRepository } from "@/lib/repositories/capabilities.repository";
import { HttpCapabilitiesRepository } from "@/lib/repositories/http-capabilities.repository";
import type { FindMeRepository } from "@/lib/repositories/find-me.repository";
import { HttpFindMeRepository } from "@/lib/repositories/http-find-me.repository";
import type { EmbedTokenRepository } from "@/lib/repositories/embed-token.repository";
import { HttpEmbedTokenRepository } from "@/lib/repositories/http-embed-token.repository";

/** Composition root: the presentation layer receives ports, not concrete adapters. */
export const authRepository: AuthRepository = new HttpAuthRepository();
export const petRepository: PetRepository = new HttpPetRepository();
export const capabilitiesRepository: CapabilitiesRepository = new HttpCapabilitiesRepository();
export const findMeRepository: FindMeRepository = new HttpFindMeRepository();
export const embedTokenRepository: EmbedTokenRepository = new HttpEmbedTokenRepository();
