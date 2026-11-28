import { ApiPropertyOptional } from '@nestjs/swagger';
import {
  ArrayMaxSize,
  ArrayMinSize,
  IsArray,
  IsInt,
  IsNotEmpty,
  IsOptional,
  IsString,
  Max,
  Min,
} from 'class-validator';

export class CreateEmbedTokenDto {
  @ApiPropertyOptional({
    type: [String],
    description: 'Lista de IDs de dispositivos del usuario (1..50)',
  })
  @IsOptional()
  @IsArray()
  @ArrayMinSize(1)
  @ArrayMaxSize(50)
  @IsString({ each: true })
  @IsNotEmpty({ each: true })
  deviceIds?: string[];

  @ApiPropertyOptional({
    description: 'ID de una mascota del usuario para emitir token de su collar',
  })
  @IsOptional()
  @IsString()
  @IsNotEmpty()
  petId?: string;

  @ApiPropertyOptional({
    minimum: 1,
    maximum: 3600,
    default: 900,
    description:
      'Vigencia del token en segundos (1..3600, default Ovenbird 900)',
  })
  @IsOptional()
  @IsInt()
  @Min(1)
  @Max(3600)
  ttlS?: number;
}
