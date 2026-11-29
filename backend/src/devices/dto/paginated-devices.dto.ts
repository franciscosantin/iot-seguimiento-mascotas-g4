import { ApiProperty } from '@nestjs/swagger';
import { PaginationMetaDto } from '../../common/pagination/pagination-meta.dto.js';
import { DeviceResponseDto } from './device-response.dto.js';

export class PaginatedDevicesDto {
  @ApiProperty({ type: [DeviceResponseDto] })
  data: DeviceResponseDto[];

  @ApiProperty({ type: PaginationMetaDto })
  meta: PaginationMetaDto;
}
