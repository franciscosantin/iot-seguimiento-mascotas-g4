import { ApiProperty } from '@nestjs/swagger';
import { IsNotEmpty, IsString } from 'class-validator';

export class LinkDeviceDto {
  @ApiProperty({
    example: 'a60cb42e-7585-4023-b570-c1ca6588ba8a',
    description: 'ID del dispositivo en Ovenbird a vincular con la mascota',
  })
  @IsString()
  @IsNotEmpty()
  deviceId: string;
}
