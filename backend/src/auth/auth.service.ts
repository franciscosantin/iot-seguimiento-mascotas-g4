import { HttpStatus, Injectable } from '@nestjs/common';
import { ConfigService } from '@nestjs/config';
import { JwtService } from '@nestjs/jwt';
import bcrypt from 'bcrypt';
import type { JwtPayload } from '../common/auth/jwt-auth.guard.js';
import { AppProblemException } from '../common/errors/app-problem.exception.js';
import { UniqueViolationError } from '../database/unique-violation.error.js';
import type { AuthTokenDto } from './dto/auth-token.dto.js';
import type { LoginDto } from './dto/login.dto.js';
import type { RegisterDto } from './dto/register.dto.js';
import {
  toUserResponse,
  type UserResponseDto,
} from './dto/user-response.dto.js';
import type { UserEntity } from './user.entity.js';
import { UsersRepository } from './users.repository.js';

const BCRYPT_ROUNDS = 10;

function normalizeEmail(email: string): string {
  return email.trim().toLowerCase();
}

@Injectable()
export class AuthService {
  constructor(
    private readonly usersRepository: UsersRepository,
    private readonly jwtService: JwtService,
    private readonly config: ConfigService,
  ) {}

  async register(dto: RegisterDto): Promise<AuthTokenDto> {
    const passwordHash = await bcrypt.hash(dto.password, BCRYPT_ROUNDS);
    try {
      // Sin consulta previa: la restricción UNIQUE resuelve dos registros simultáneos.
      const user = await this.usersRepository.create({
        email: normalizeEmail(dto.email),
        passwordHash,
        name: dto.name,
        phone: dto.phone ?? null,
      });
      return await this.issueToken(user);
    } catch (error) {
      if (error instanceof UniqueViolationError) {
        throw new AppProblemException(
          HttpStatus.CONFLICT,
          'EMAIL_ALREADY_EXISTS',
          'Email is already registered',
        );
      }
      throw error;
    }
  }

  async login(dto: LoginDto): Promise<AuthTokenDto> {
    const user = await this.usersRepository.findByEmail(
      normalizeEmail(dto.email),
    );
    // Mismo error para email inexistente y contraseña incorrecta: no revela qué emails existen.
    if (!user || !(await bcrypt.compare(dto.password, user.passwordHash))) {
      throw new AppProblemException(
        HttpStatus.UNAUTHORIZED,
        'INVALID_CREDENTIALS',
        'Invalid email or password',
      );
    }
    return this.issueToken(user);
  }

  async me(userId: string): Promise<UserResponseDto> {
    const user = await this.usersRepository.findById(userId);
    if (!user) {
      throw new AppProblemException(
        HttpStatus.UNAUTHORIZED,
        'UNAUTHORIZED',
        'Missing or invalid access token',
      );
    }
    return toUserResponse(user);
  }

  private async issueToken(user: UserEntity): Promise<AuthTokenDto> {
    const payload: JwtPayload = { sub: user.id, email: user.email };
    return {
      accessToken: await this.jwtService.signAsync(payload),
      tokenType: 'Bearer',
      expiresIn: this.config.getOrThrow<number>('JWT_EXPIRES_IN'),
    };
  }
}
