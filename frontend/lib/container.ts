import type { AuthRepository } from "@/lib/repositories/auth.repository";
import { HttpAuthRepository } from "@/lib/repositories/http-auth.repository";
import { FakeAuthRepository } from "./repositories/fake-auth.repository";
import { FakePetRepository } from "./repositories/fake-pet.repository";
import type { PetRepository } from "@/lib/repositories/pet.repository";
import { HttpPetRepository } from "@/lib/repositories/http-pet.repository";
import type { CapabilitiesRepository } from "@/lib/repositories/capabilities.repository";
import { HttpCapabilitiesRepository } from "@/lib/repositories/http-capabilities.repository";
import { FakeCapabilitiesRepository } from "./repositories/fake-capabilities.repository";
import type { FindMeRepository } from "@/lib/repositories/find-me.repository";
import { HttpFindMeRepository } from "@/lib/repositories/http-find-me.repository";
import { FakeFindMeRepository } from "./repositories/fake-find-me.repository";
import type { EmbedTokenRepository } from "@/lib/repositories/embed-token.repository";
import { HttpEmbedTokenRepository } from "@/lib/repositories/http-embed-token.repository";
import { FakeEmbedTokenRepository } from "./repositories/fake-embed-token.repository";
import type { DeviceRepository } from "@/lib/repositories/device.repository";
import { HttpDeviceRepository } from "@/lib/repositories/http-device.repository";
import { FakeDeviceRepository } from "./repositories/fake-device.repository";

/** Composition root: the presentation layer receives ports, not concrete adapters. */
const useFakes = process.env.NEXT_PUBLIC_DATA_MODE === "fake";

export const authRepository: AuthRepository = useFakes
  ? new FakeAuthRepository()
  : new HttpAuthRepository();
export const petRepository: PetRepository = useFakes
  ? new FakePetRepository()
  : new HttpPetRepository();
export const capabilitiesRepository: CapabilitiesRepository = useFakes
  ? new FakeCapabilitiesRepository()
  : new HttpCapabilitiesRepository();
export const findMeRepository: FindMeRepository = useFakes
  ? new FakeFindMeRepository()
  : new HttpFindMeRepository();
export const embedTokenRepository: EmbedTokenRepository = useFakes
  ? new FakeEmbedTokenRepository()
  : new HttpEmbedTokenRepository();
export const deviceRepository: DeviceRepository = useFakes
  ? new FakeDeviceRepository()
  : new HttpDeviceRepository();
