import { ApiProperty } from '@nestjs/swagger';
import { PaginationMetaDto } from '../../common/pagination/pagination-meta.dto.js';
import { PetResponseDto } from './pet-response.dto.js';

export class PaginatedPetsDto {
  @ApiProperty({ type: [PetResponseDto] })
  data: PetResponseDto[];

  @ApiProperty({ type: PaginationMetaDto })
  meta: PaginationMetaDto;
}
