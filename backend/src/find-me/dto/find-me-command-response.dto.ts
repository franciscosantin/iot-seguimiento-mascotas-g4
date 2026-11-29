import { ApiProperty } from '@nestjs/swagger';

export type FindMeInitialStatus = 'pending' | 'acked';

/** Modelo `FindMeCommand` de la variante `find-and-guide`. */
export class FindMeCommandResponseDto {
  @ApiProperty()
  commandId: string;

  @ApiProperty()
  petId: string;

  @ApiProperty()
  deviceId: string;

  @ApiProperty({ minimum: 0, maximum: 60, example: 10 })
  durationS: number;

  @ApiProperty({ enum: ['pending', 'acked'], example: 'pending' })
  status: FindMeInitialStatus;

  @ApiProperty({ example: '2026-11-27T21:28:17.943Z' })
  createdAt: string;

  @ApiProperty({ example: '2026-11-27T21:33:47.943Z' })
  expiresAt: string;
}
