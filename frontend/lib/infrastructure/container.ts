import type {
  AuthRepository,
  CapabilitiesRepository,
  DeviceRepository,
  EmbedTokenRepository,
  FindMeRepository,
  PetRepository,
} from "@/lib/domain/ports/repositories";
import { HttpAuthRepository } from "@/lib/infrastructure/http/repositories/http-auth.repository";
import { FakeAuthRepository } from "@/lib/infrastructure/fake/repositories/fake-auth.repository";
import { FakePetRepository } from "@/lib/infrastructure/fake/repositories/fake-pet.repository";
import { HttpPetRepository } from "@/lib/infrastructure/http/repositories/http-pet.repository";
import { HttpCapabilitiesRepository } from "@/lib/infrastructure/http/repositories/http-capabilities.repository";
import { FakeCapabilitiesRepository } from "@/lib/infrastructure/fake/repositories/fake-capabilities.repository";
import { HttpFindMeRepository } from "@/lib/infrastructure/http/repositories/http-find-me.repository";
import { FakeFindMeRepository } from "@/lib/infrastructure/fake/repositories/fake-find-me.repository";
import { HttpEmbedTokenRepository } from "@/lib/infrastructure/http/repositories/http-embed-token.repository";
import { FakeEmbedTokenRepository } from "@/lib/infrastructure/fake/repositories/fake-embed-token.repository";
import { HttpDeviceRepository } from "@/lib/infrastructure/http/repositories/http-device.repository";
import { FakeDeviceRepository } from "@/lib/infrastructure/fake/repositories/fake-device.repository";
import type { UseCases } from "@/lib/domain/use-cases";
import { createAuthUseCases } from "@/lib/domain/use-cases/auth";
import { createPetUseCases } from "@/lib/domain/use-cases/pets";
import { createDeviceUseCases } from "@/lib/domain/use-cases/devices";
import { createCapabilitiesUseCases } from "@/lib/domain/use-cases/capabilities";
import { createFindMeUseCases } from "@/lib/domain/use-cases/find-me";
import { createEmbedTokenUseCases } from "@/lib/domain/use-cases/embed-token";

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
