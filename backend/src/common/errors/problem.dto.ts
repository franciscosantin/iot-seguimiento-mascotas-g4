import { ApiProperty, ApiPropertyOptional } from '@nestjs/swagger';

export class ProblemFieldErrorDto {
  @ApiProperty({ example: 'password' })
  field: string;

  @ApiProperty({
    example: 'password must be longer than or equal to 8 characters',
  })
  message: string;
}

/** Cuerpo de error RFC 9457, para documentar las respuestas de error en Swagger. */
export class ProblemDto {
  @ApiProperty({ example: 'about:blank' })
  type: string;

  @ApiProperty({ example: 'Not Found' })
  title: string;

  @ApiProperty({ example: 404 })
  status: number;

  @ApiProperty({ example: 'Pet not found' })
  detail: string;

  @ApiProperty({ example: 'PET_NOT_FOUND', description: 'UPPER_SNAKE_CASE' })
  code: string;

  @ApiPropertyOptional({ type: [ProblemFieldErrorDto] })
  errors?: ProblemFieldErrorDto[];
}
