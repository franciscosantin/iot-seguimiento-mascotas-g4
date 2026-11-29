import type {
  AuthSession,
  Capabilities,
  CommandStatus,
  CreatePetInput,
  Device,
  EmbedToken,
  FindMeCommand,
  ListDevicesParams,
  ListPetsParams,
  LoginInput,
  Paginated,
  PairingCode,
  Pet,
  RegisterInput,
  UpdatePetInput,
  User,
} from "@/lib/domain/entities";

/** Ports consumed by use cases. Adapters implement these; nothing here imports infrastructure. */

export interface AuthRepository {
  register(input: RegisterInput): Promise<AuthSession>;
  login(input: LoginInput): Promise<AuthSession>;
  me(): Promise<User>;
  logout(): Promise<void>;
}

export interface PetRepository {
  list(params?: ListPetsParams): Promise<Paginated<Pet>>;
  get(petId: string): Promise<Pet>;
  create(input: CreatePetInput): Promise<Pet>;
  update(petId: string, input: UpdatePetInput): Promise<Pet>;
  remove(petId: string): Promise<void>;
}

export interface DeviceRepository {
  createCode(label?: string): Promise<PairingCode>;
  list(params?: ListDevicesParams): Promise<Paginated<Device>>;
  link(petId: string, deviceId: string): Promise<Pet>;
  unlink(petId: string): Promise<void>;
}

export interface CapabilitiesRepository {
  get(): Promise<Capabilities>;
}

export interface FindMeRepository {
  send(petId: string, durationS: number): Promise<FindMeCommand>;
  status(petId: string, commandId: string): Promise<CommandStatus>;
}

export interface EmbedTokenRepository {
  get(): Promise<EmbedToken>;
}
