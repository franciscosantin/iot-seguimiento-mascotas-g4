import type {
  AuthRepository,
  CapabilitiesRepository,
  DeviceRepository,
  EmbedTokenRepository,
  FindMeRepository,
  PetRepository,
} from "@/lib/ports/repositories";
import { HttpAuthRepository } from "@/lib/repositories/http-auth.repository";
import { FakeAuthRepository } from "./repositories/fake-auth.repository";
import { FakePetRepository } from "./repositories/fake-pet.repository";
import { HttpPetRepository } from "@/lib/repositories/http-pet.repository";
import { HttpCapabilitiesRepository } from "@/lib/repositories/http-capabilities.repository";
import { FakeCapabilitiesRepository } from "./repositories/fake-capabilities.repository";
import { HttpFindMeRepository } from "@/lib/repositories/http-find-me.repository";
import { FakeFindMeRepository } from "./repositories/fake-find-me.repository";
import { HttpEmbedTokenRepository } from "@/lib/repositories/http-embed-token.repository";
import { FakeEmbedTokenRepository } from "./repositories/fake-embed-token.repository";
import { HttpDeviceRepository } from "@/lib/repositories/http-device.repository";
import { FakeDeviceRepository } from "./repositories/fake-device.repository";
import type { UseCases } from "@/lib/use-cases";
import { createAuthUseCases } from "@/lib/use-cases/auth";
import { createPetUseCases } from "@/lib/use-cases/pets";
import { createDeviceUseCases } from "@/lib/use-cases/devices";
import { createCapabilitiesUseCases } from "@/lib/use-cases/capabilities";
import { createFindMeUseCases } from "@/lib/use-cases/find-me";
import { createEmbedTokenUseCases } from "@/lib/use-cases/embed-token";

/** Composition root: adapters are wired into use cases; hooks never see them. */
const useFakes = process.env.NEXT_PUBLIC_DATA_MODE === "fake";

const authRepository: AuthRepository = useFakes
  ? new FakeAuthRepository()
  : new HttpAuthRepository();
const petRepository: PetRepository = useFakes
  ? new FakePetRepository()
  : new HttpPetRepository();
const capabilitiesRepository: CapabilitiesRepository = useFakes
  ? new FakeCapabilitiesRepository()
  : new HttpCapabilitiesRepository();
const findMeRepository: FindMeRepository = useFakes
  ? new FakeFindMeRepository()
  : new HttpFindMeRepository();
const embedTokenRepository: EmbedTokenRepository = useFakes
  ? new FakeEmbedTokenRepository()
  : new HttpEmbedTokenRepository();
const deviceRepository: DeviceRepository = useFakes
  ? new FakeDeviceRepository()
  : new HttpDeviceRepository();

export const useCases: UseCases = {
  auth: createAuthUseCases(authRepository),
  pets: createPetUseCases(petRepository),
  devices: createDeviceUseCases(deviceRepository),
  capabilities: createCapabilitiesUseCases(capabilitiesRepository),
  findMe: createFindMeUseCases(findMeRepository),
  embedToken: createEmbedTokenUseCases(embedTokenRepository),
};
