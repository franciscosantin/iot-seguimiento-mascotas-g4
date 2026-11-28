import {
  Body,
  Controller,
  Delete,
  HttpCode,
  HttpStatus,
  Param,
  Put,
  UseGuards,
} from '@nestjs/common';
import {
  ApiBadGatewayResponse,
  ApiBadRequestResponse,
  ApiBearerAuth,
  ApiConflictResponse,
  ApiNoContentResponse,
  ApiNotFoundResponse,
  ApiOkResponse,
  ApiServiceUnavailableResponse,
  ApiTags,
  ApiUnauthorizedResponse,
} from '@nestjs/swagger';
import type { AuthenticatedUser } from '../common/auth/authenticated-user.js';
import { CurrentUser } from '../common/auth/current-user.decorator.js';
import { JwtAuthGuard } from '../common/auth/jwt-auth.guard.js';
import { ProblemDto } from '../common/errors/problem.dto.js';
import { PetResponseDto } from '../pets/dto/pet-response.dto.js';
import { DevicesService } from './devices.service.js';
import { LinkDeviceDto } from './dto/link-device.dto.js';

@ApiTags('devices')
@ApiBearerAuth()
@ApiUnauthorizedResponse({ type: ProblemDto, description: 'UNAUTHORIZED' })
@UseGuards(JwtAuthGuard)
@Controller('pets/:petId/device')
export class PetDeviceController {
  constructor(private readonly devicesService: DevicesService) {}

  @Put()
  @ApiOkResponse({ type: PetResponseDto })
  @ApiBadRequestResponse({ type: ProblemDto, description: 'VALIDATION_ERROR' })
  @ApiNotFoundResponse({
    type: ProblemDto,
    description: 'PET_NOT_FOUND | DEVICE_NOT_FOUND',
  })
  @ApiConflictResponse({
    type: ProblemDto,
    description: 'DEVICE_ALREADY_LINKED | PET_ALREADY_HAS_DEVICE',
  })
  @ApiBadGatewayResponse({ type: ProblemDto, description: 'UPSTREAM_ERROR' })
  @ApiServiceUnavailableResponse({
    type: ProblemDto,
    description: 'UPSTREAM_UNAVAILABLE',
  })
  link(
    @CurrentUser() user: AuthenticatedUser,
    @Param('petId') petId: string,
    @Body() dto: LinkDeviceDto,
  ): Promise<PetResponseDto> {
    return this.devicesService.linkDevice(user.id, petId, dto);
  }

  @Delete()
  @HttpCode(HttpStatus.NO_CONTENT)
  @ApiNoContentResponse()
  @ApiNotFoundResponse({ type: ProblemDto, description: 'PET_NOT_FOUND' })
  unlink(
    @CurrentUser() user: AuthenticatedUser,
    @Param('petId') petId: string,
  ): Promise<void> {
    return this.devicesService.unlinkDevice(user.id, petId);
  }
}
