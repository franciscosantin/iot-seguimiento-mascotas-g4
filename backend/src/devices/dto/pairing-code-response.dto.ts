import { ApiProperty } from '@nestjs/swagger';

export class PairingCodeResponseDto {
  @ApiProperty({ example: 'AB12CD34' })
  code: string;

  @ApiProperty({ example: '2026-11-27T21:38:17.943Z' })
  expiresAt: string;
}
