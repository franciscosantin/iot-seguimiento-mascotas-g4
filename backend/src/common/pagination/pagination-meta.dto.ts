import { ApiProperty } from '@nestjs/swagger';

/** `meta` de las respuestas paginadas, para documentarlas en Swagger. */
export class PaginationMetaDto {
  @ApiProperty({ example: 1 })
  page: number;

  @ApiProperty({ example: 20 })
  limit: number;

  @ApiProperty({ example: 3 })
  total: number;
}
