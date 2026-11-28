import { ApiProperty } from '@nestjs/swagger';

export type ApiCommandStatus = 'pending' | 'acked' | 'failed' | 'expired';

/** Modelo `CommandStatus` de la variante `find-and-guide`. */
export class CommandStatusResponseDto {
  @ApiProperty()
  commandId: string;

  @ApiProperty()
  petId: string;

  @ApiProperty()
  deviceId: string;

  @ApiProperty({
    enum: ['pending', 'acked', 'failed', 'expired'],
    example: 'acked',
  })
  status: ApiCommandStatus;

  @ApiProperty({
    type: String,
    nullable: true,
    example: null,
    description:
      'Motivo en caso de fallo (ej. "no_response", "busy", "unsupported", "invalid_param") o null',
  })
  detail: string | null;

  @ApiProperty({ example: '2026-11-27T21:28:19.120Z' })
  updatedAt: string;
}
