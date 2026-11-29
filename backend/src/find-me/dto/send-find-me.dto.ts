import { ApiPropertyOptional } from '@nestjs/swagger';
import { IsInt, IsOptional, Max, Min } from 'class-validator';

export class SendFindMeDto {
  @ApiPropertyOptional({
    minimum: 0,
    maximum: 60,
    default: 10,
    description:
      'Duración del aviso sonoro/luminoso en segundos (0..60; 0 = detener)',
  })
  @IsOptional()
  @IsInt()
  @Min(0)
  @Max(60)
  durationS?: number;
}
