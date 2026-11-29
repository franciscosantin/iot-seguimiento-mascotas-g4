import { ApiProperty } from '@nestjs/swagger';

export class EmbedTokenResponseDto {
  @ApiProperty()
  token: string;

  @ApiProperty({ example: '2026-11-27T21:43:17.943Z' })
  expiresAt: string;
}
