import { ApiProperty } from '@nestjs/swagger';
import type { UserEntity } from '../user.entity.js';

/** Modelo `User` del contrato de interoperabilidad. */
export class UserResponseDto {
  @ApiProperty()
  id: string;

  @ApiProperty({ example: 'ana@example.com' })
  email: string;

  @ApiProperty({ example: 'Ana' })
  name: string;

  @ApiProperty({ type: String, nullable: true })
  phone: string | null;
}

// Campo por campo: `passwordHash` nunca sale de la capa de servicio.
export function toUserResponse(user: UserEntity): UserResponseDto {
  return {
    id: user.id,
    email: user.email,
    name: user.name,
    phone: user.phone,
  };
}
