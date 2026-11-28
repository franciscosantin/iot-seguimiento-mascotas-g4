import {
  Body,
  Controller,
  Get,
  HttpCode,
  HttpStatus,
  Param,
  Post,
  UseGuards,
} from '@nestjs/common';
import {
  ApiAcceptedResponse,
  ApiBadGatewayResponse,
  ApiBadRequestResponse,
  ApiBearerAuth,
  ApiConflictResponse,
  ApiExtension,
  ApiNotFoundResponse,
  ApiOkResponse,
  ApiServiceUnavailableResponse,
  ApiTags,
  ApiTooManyRequestsResponse,
  ApiUnauthorizedResponse,
  ApiUnprocessableEntityResponse,
} from '@nestjs/swagger';
import type { AuthenticatedUser } from '../common/auth/authenticated-user.js';
import { CurrentUser } from '../common/auth/current-user.decorator.js';
import { JwtAuthGuard } from '../common/auth/jwt-auth.guard.js';
import { ProblemDto } from '../common/errors/problem.dto.js';
import { CommandStatusResponseDto } from './dto/command-status-response.dto.js';
import { FindMeCommandResponseDto } from './dto/find-me-command-response.dto.js';
import { SendFindMeDto } from './dto/send-find-me.dto.js';
import { FindMeService } from './find-me.service.js';

@ApiTags('find-me')
@ApiBearerAuth()
@ApiUnauthorizedResponse({ type: ProblemDto, description: 'UNAUTHORIZED' })
@UseGuards(JwtAuthGuard)
@Controller('pets/:petId')
export class FindMeController {
  constructor(private readonly findMeService: FindMeService) {}

  @Post('find-me')
  @HttpCode(HttpStatus.ACCEPTED)
  @ApiExtension('x-variant', 'find-and-guide')
  @ApiAcceptedResponse({ type: FindMeCommandResponseDto })
  @ApiBadRequestResponse({ type: ProblemDto, description: 'VALIDATION_ERROR' })
  @ApiNotFoundResponse({ type: ProblemDto, description: 'PET_NOT_FOUND' })
  @ApiConflictResponse({ type: ProblemDto, description: 'PET_WITHOUT_DEVICE' })
  @ApiUnprocessableEntityResponse({
    type: ProblemDto,
    description: 'UNPROCESSABLE_ENTITY',
  })
  @ApiTooManyRequestsResponse({
    type: ProblemDto,
    description: 'RATE_LIMIT_EXCEEDED',
  })
  @ApiBadGatewayResponse({ type: ProblemDto, description: 'UPSTREAM_ERROR' })
  @ApiServiceUnavailableResponse({
    type: ProblemDto,
    description: 'UPSTREAM_UNAVAILABLE',
  })
  sendFindMe(
    @CurrentUser() user: AuthenticatedUser,
    @Param('petId') petId: string,
    @Body() dto: SendFindMeDto = {},
  ): Promise<FindMeCommandResponseDto> {
    return this.findMeService.sendFindMe(user.id, petId, dto);
  }

  @Get('commands/:commandId')
  @ApiExtension('x-variant', 'find-and-guide')
  @ApiOkResponse({ type: CommandStatusResponseDto })
  @ApiNotFoundResponse({
    type: ProblemDto,
    description: 'PET_NOT_FOUND | COMMAND_NOT_FOUND',
  })
  @ApiTooManyRequestsResponse({
    type: ProblemDto,
    description: 'RATE_LIMIT_EXCEEDED',
  })
  @ApiBadGatewayResponse({ type: ProblemDto, description: 'UPSTREAM_ERROR' })
  @ApiServiceUnavailableResponse({
    type: ProblemDto,
    description: 'UPSTREAM_UNAVAILABLE',
  })
  getCommandStatus(
    @CurrentUser() user: AuthenticatedUser,
    @Param('petId') petId: string,
    @Param('commandId') commandId: string,
  ): Promise<CommandStatusResponseDto> {
    return this.findMeService.getCommandStatus(user.id, petId, commandId);
  }
}
