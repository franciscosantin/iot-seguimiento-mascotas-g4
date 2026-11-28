import 'reflect-metadata';
import { plainToInstance, Type } from 'class-transformer';
import {
  IsInt,
  IsNotEmpty,
  IsString,
  Matches,
  Max,
  Min,
  MinLength,
  validateSync,
} from 'class-validator';

export class EnvironmentVariables {
  @Type(() => Number)
  @IsInt()
  @Min(1)
  @Max(65535)
  PORT: number = 3001;

  @Matches(/^postgres(ql)?:\/\/.+/, {
    message: 'DATABASE_URL must be a postgresql:// connection string',
  })
  DATABASE_URL: string;

  @IsString()
  @MinLength(32)
  JWT_SECRET: string;

  /** Vigencia del access token, en segundos. */
  @Type(() => Number)
  @IsInt()
  @Min(60)
  JWT_EXPIRES_IN: number = 3600;

  @Matches(/^https?:\/\/.+/, {
    message: 'OVENBIRD_URL must be an http:// or https:// URL',
  })
  OVENBIRD_URL: string;

  @IsString()
  @IsNotEmpty()
  OVENBIRD_CLIENT_ID: string;

  @IsString()
  @IsNotEmpty()
  OVENBIRD_CLIENT_SECRET: string;

  /** Vigencia del comando find_me en Ovenbird, en segundos. */
  @Type(() => Number)
  @IsInt()
  @Min(1)
  @Max(3600)
  FIND_ME_TTL_S: number = 330;
}

export function validateEnv(
  config: Record<string, unknown>,
): EnvironmentVariables {
  const validated = plainToInstance(EnvironmentVariables, config);
  const errors = validateSync(validated);
  if (errors.length > 0) {
    const messages = errors.flatMap((error) =>
      Object.values(error.constraints ?? {}),
    );
    throw new Error(`Invalid environment variables: ${messages.join('; ')}`);
  }
  return validated;
}
