import { Controller, Get, Query, UseGuards } from '@nestjs/common';
import {
  ApiBadGatewayResponse,
  ApiBadRequestResponse,
  ApiBearerAuth,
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
import type { Paginated } from '../common/pagination/paginated.js';
import { PaginationQueryDto } from '../common/pagination/pagination-query.dto.js';
import { DevicesService } from './devices.service.js';
import type { DeviceResponseDto } from './dto/device-response.dto.js';
import { PaginatedDevicesDto } from './dto/paginated-devices.dto.js';

@ApiTags('devices')
@ApiBearerAuth()
@ApiUnauthorizedResponse({ type: ProblemDto, description: 'UNAUTHORIZED' })
@UseGuards(JwtAuthGuard)
@Controller('devices')
export class DevicesController {
  constructor(private readonly devicesService: DevicesService) {}

  @Get()
  @ApiOkResponse({ type: PaginatedDevicesDto })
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
  list(
    @CurrentUser() user: AuthenticatedUser,
    @Query() query: PaginationQueryDto,
  ): Promise<Paginated<DeviceResponseDto>> {
    return this.devicesService.listDevices(user.id, query);
  }
}
