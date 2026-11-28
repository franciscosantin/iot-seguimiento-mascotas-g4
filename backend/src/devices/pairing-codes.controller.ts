import { Body, Controller, Post, UseGuards } from '@nestjs/common';
import {
  ApiBadGatewayResponse,
  ApiBadRequestResponse,
  ApiBearerAuth,
  ApiCreatedResponse,
  ApiServiceUnavailableResponse,
  ApiTags,
  ApiTooManyRequestsResponse,
  ApiUnauthorizedResponse,
} from '@nestjs/swagger';
import type { AuthenticatedUser } from '../common/auth/authenticated-user.js';
import { CurrentUser } from '../common/auth/current-user.decorator.js';
import { JwtAuthGuard } from '../common/auth/jwt-auth.guard.js';
import { ProblemDto } from '../common/errors/problem.dto.js';
import { DevicesService } from './devices.service.js';
import { CreatePairingCodeDto } from './dto/create-pairing-code.dto.js';
import { PairingCodeResponseDto } from './dto/pairing-code-response.dto.js';

@ApiTags('devices')
@ApiBearerAuth()
@ApiUnauthorizedResponse({ type: ProblemDto, description: 'UNAUTHORIZED' })
@UseGuards(JwtAuthGuard)
@Controller('pairing-codes')
export class PairingCodesController {
  constructor(private readonly devicesService: DevicesService) {}

  @Post()
  @ApiCreatedResponse({ type: PairingCodeResponseDto })
  @ApiBadRequestResponse({ type: ProblemDto, description: 'VALIDATION_ERROR' })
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
    @Body() dto: CreatePairingCodeDto,
  ): Promise<PairingCodeResponseDto> {
    return this.devicesService.createPairingCode(user.id, dto);
  }
}
