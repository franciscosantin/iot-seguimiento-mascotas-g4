import { ApiProperty } from '@nestjs/swagger';

export class CapabilitiesResponseDto {
  @ApiProperty({ example: '1' })
  apiVersion: string;

  @ApiProperty({ type: [String], example: ['find-and-guide'] })
  variants: string[];
}
