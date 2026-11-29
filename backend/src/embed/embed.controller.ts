import {
  Body,
  Controller,
  HttpCode,
  HttpStatus,
  Post,
  UseGuards,
} from '@nestjs/common';
import {
  ApiBadGatewayResponse,
  ApiBadRequestResponse,
  ApiBearerAuth,
  ApiConflictResponse,
  ApiForbiddenResponse,
  ApiNotFoundResponse,
  ApiOkResponse,
  ApiServiceUnavailableResponse,
  ApiTags,
  ApiTooManyRequestsResponse,
  ApiUnauthorizedResponse,
} from '@nestjs/swagger';
import type { AuthenticatedUser } from '../common/auth/authenticated-user.js';
import { CurrentUser } from '../common/auth/current-user.decorator.js';
import { JwtAuthGuard } from '../common/auth/jwt-auth.guard.js';
import { ProblemDto } from '../common/errors/problem.dto.js';
import { CreateEmbedTokenDto } from './dto/create-embed-token.dto.js';
import { EmbedTokenResponseDto } from './dto/embed-token-response.dto.js';
import { EmbedService } from './embed.service.js';

@ApiTags('embed')
@ApiBearerAuth()
@ApiUnauthorizedResponse({ type: ProblemDto, description: 'UNAUTHORIZED' })
@UseGuards(JwtAuthGuard)
@Controller('embed-token')
export class EmbedController {
  constructor(private readonly embedService: EmbedService) {}

  @Post()
  @HttpCode(HttpStatus.OK)
  @ApiOkResponse({ type: EmbedTokenResponseDto })
  @ApiBadRequestResponse({ type: ProblemDto, description: 'VALIDATION_ERROR' })
  @ApiForbiddenResponse({ type: ProblemDto, description: 'FORBIDDEN' })
  @ApiNotFoundResponse({ type: ProblemDto, description: 'PET_NOT_FOUND' })
  @ApiConflictResponse({ type: ProblemDto, description: 'NO_LINKED_DEVICES' })
  @ApiTooManyRequestsResponse({
    type: ProblemDto,
    description: 'RATE_LIMIT_EXCEEDED',
  })
  @ApiBadGatewayResponse({ type: ProblemDto, description: 'UPSTREAM_ERROR' })
  @ApiServiceUnavailableResponse({
    type: ProblemDto,
    description: 'UPSTREAM_UNAVAILABLE',
  })
  create(
    @CurrentUser() user: AuthenticatedUser,
    @Body() dto: CreateEmbedTokenDto = {},
  ): Promise<EmbedTokenResponseDto> {
    return this.embedService.createToken(user.id, dto);
  }
}
