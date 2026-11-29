import type { createAuthUseCases } from "./auth";
import type { createCapabilitiesUseCases } from "./capabilities";
import type { createDeviceUseCases } from "./devices";
import type { createEmbedTokenUseCases } from "./embed-token";
import type { createFindMeUseCases } from "./find-me";
import type { createPetUseCases } from "./pets";

/** Bundle handed to the UI through context; factories stay framework-free. */
export type UseCases = {
  auth: ReturnType<typeof createAuthUseCases>;
  pets: ReturnType<typeof createPetUseCases>;
  devices: ReturnType<typeof createDeviceUseCases>;
  capabilities: ReturnType<typeof createCapabilitiesUseCases>;
  findMe: ReturnType<typeof createFindMeUseCases>;
  embedToken: ReturnType<typeof createEmbedTokenUseCases>;
};
