import { ApiProperty } from '@nestjs/swagger';

/** Modelo `AuthToken` del contrato de interoperabilidad. */
export class AuthTokenDto {
  @ApiProperty()
  accessToken: string;

  @ApiProperty({ enum: ['Bearer'] })
  tokenType: 'Bearer';

  @ApiProperty({ example: 3600, description: 'Vigencia en segundos' })
  expiresIn: number;
}
