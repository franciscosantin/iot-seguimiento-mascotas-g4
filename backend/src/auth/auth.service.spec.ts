import { jest } from '@jest/globals';
import type { ConfigService } from '@nestjs/config';
import type { JwtService } from '@nestjs/jwt';
import bcrypt from 'bcrypt';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import { UniqueViolationError } from '../database/unique-violation.error.js';
import { AuthService } from './auth.service.js';
import type { UserEntity } from './user.entity.js';
import type { NewUser, UsersRepository } from './users.repository.js';

function buildUser(overrides: Partial<UserEntity> = {}): UserEntity {
  return {
    id: 'user-1',
    email: 'ana@example.com',
    passwordHash: 'hash',
    name: 'Ana',
    phone: null,
    createdAt: new Date('2026-11-23T10:00:00.000Z'),
    updatedAt: new Date('2026-11-23T10:00:00.000Z'),
    ...overrides,
  };
}

describe('AuthService', () => {
  const repository = {
    create: jest.fn<UsersRepository['create']>(),
    findByEmail: jest.fn<UsersRepository['findByEmail']>(),
    findById: jest.fn<UsersRepository['findById']>(),
  };
  const jwtService = { signAsync: jest.fn<() => Promise<string>>() };
  const config = { getOrThrow: jest.fn<() => number>() };
  const service = new AuthService(
    repository as unknown as UsersRepository,
    jwtService as unknown as JwtService,
    config as unknown as ConfigService,
  );

  const expectProblem = async (
    promise: Promise<unknown>,
    status: number,
    code: string,
  ) => {
    const error = await promise.catch((e: unknown) => e);

    expect(error).toBeInstanceOf(AppProblemException);
    expect((error as AppProblemException).getStatus()).toBe(status);
    expect((error as AppProblemException).code).toBe(code);
  };

  beforeEach(() => {
    jest.resetAllMocks();
    jwtService.signAsync.mockResolvedValue('signed-token');
    config.getOrThrow.mockReturnValue(3600);
  });

  describe('register', () => {
    const dto = {
      email: 'ana@example.com',
      password: 'secreto123',
      name: 'Ana',
    };

    beforeEach(() => {
      repository.create.mockImplementation((data: NewUser) =>
        Promise.resolve(buildUser(data)),
      );
    });

    it('devuelve un AuthToken firmado para el usuario creado', async () => {
      const token = await service.register(dto);

      expect(token).toEqual({
        accessToken: 'signed-token',
        tokenType: 'Bearer',
        expiresIn: 3600,
      });
      expect(jwtService.signAsync).toHaveBeenCalledWith({
        sub: 'user-1',
        email: 'ana@example.com',
      });
    });

    it('guarda un hash bcrypt, nunca la contraseña en texto plano', async () => {
      await service.register(dto);

      const [{ passwordHash }] = repository.create.mock.calls[0];
      expect(passwordHash).not.toBe('secreto123');
      expect(passwordHash).toMatch(/^\$2[aby]\$/);
      await expect(bcrypt.compare('secreto123', passwordHash)).resolves.toBe(
        true,
      );
    });

    it('guarda el email en minúsculas y sin espacios', async () => {
      await service.register({ ...dto, email: '  Ana@Example.COM ' });

      expect(repository.create).toHaveBeenCalledWith(
        expect.objectContaining({ email: 'ana@example.com' }),
      );
    });

    it('guarda phone en null cuando no se envía', async () => {
      await service.register(dto);

      expect(repository.create).toHaveBeenCalledWith(
        expect.objectContaining({ phone: null }),
      );
    });

    it('lanza 409 EMAIL_ALREADY_EXISTS si el email ya está registrado', async () => {
      repository.create.mockRejectedValue(new UniqueViolationError());

      await expectProblem(service.register(dto), 409, 'EMAIL_ALREADY_EXISTS');
    });

    it('propaga sin convertir cualquier otro error', async () => {
      const failure = new Error('connection lost');
      repository.create.mockRejectedValue(failure);

      await expect(service.register(dto)).rejects.toBe(failure);
    });
  });

  describe('login', () => {
    let user: UserEntity;

    beforeAll(async () => {
      user = buildUser({ passwordHash: await bcrypt.hash('secreto123', 4) });
    });

    it('devuelve un AuthToken con credenciales válidas', async () => {
      repository.findByEmail.mockResolvedValue(user);

      const token = await service.login({
        email: 'ana@example.com',
        password: 'secreto123',
      });

      expect(token).toEqual({
        accessToken: 'signed-token',
        tokenType: 'Bearer',
        expiresIn: 3600,
      });
    });

    it('busca el email normalizado aunque llegue con mayúsculas', async () => {
      repository.findByEmail.mockResolvedValue(user);

      await service.login({
        email: ' Ana@Example.COM',
        password: 'secreto123',
      });

      expect(repository.findByEmail).toHaveBeenCalledWith('ana@example.com');
    });

    it('lanza 401 INVALID_CREDENTIALS con una contraseña incorrecta', async () => {
      repository.findByEmail.mockResolvedValue(user);

      await expectProblem(
        service.login({ email: 'ana@example.com', password: 'incorrecta' }),
        401,
        'INVALID_CREDENTIALS',
      );
      expect(jwtService.signAsync).not.toHaveBeenCalled();
    });

    it('lanza el mismo 401 si el email no existe', async () => {
      repository.findByEmail.mockResolvedValue(null);

      await expectProblem(
        service.login({ email: 'nadie@example.com', password: 'secreto123' }),
        401,
        'INVALID_CREDENTIALS',
      );
    });
  });

  describe('me', () => {
    it('devuelve el User del contrato, sin passwordHash', async () => {
      repository.findById.mockResolvedValue(buildUser({ phone: '2235550000' }));

      await expect(service.me('user-1')).resolves.toEqual({
        id: 'user-1',
        email: 'ana@example.com',
        name: 'Ana',
        phone: '2235550000',
      });
      expect(repository.findById).toHaveBeenCalledWith('user-1');
    });

    it('lanza 401 UNAUTHORIZED si el usuario ya no existe', async () => {
      repository.findById.mockResolvedValue(null);

      await expectProblem(service.me('user-1'), 401, 'UNAUTHORIZED');
    });
  });
});
