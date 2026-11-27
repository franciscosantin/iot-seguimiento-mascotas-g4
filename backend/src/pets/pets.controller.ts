import {
  Body,
  Controller,
  Delete,
  Get,
  HttpCode,
  HttpStatus,
  Param,
  Patch,
  Post,
  Query,
  UseGuards,
} from '@nestjs/common';
import {
  ApiBadRequestResponse,
  ApiBearerAuth,
  ApiCreatedResponse,
  ApiNoContentResponse,
  ApiNotFoundResponse,
  ApiOkResponse,
  ApiTags,
  ApiUnauthorizedResponse,
} from '@nestjs/swagger';
import type { AuthenticatedUser } from '../common/auth/authenticated-user.js';
import { CurrentUser } from '../common/auth/current-user.decorator.js';
import { JwtAuthGuard } from '../common/auth/jwt-auth.guard.js';
import { ProblemDto } from '../common/errors/problem.dto.js';
import type { Paginated } from '../common/pagination/paginated.js';
import { PaginationQueryDto } from '../common/pagination/pagination-query.dto.js';
import { CreatePetDto } from './dto/create-pet.dto.js';
import { PaginatedPetsDto } from './dto/paginated-pets.dto.js';
import { PetResponseDto } from './dto/pet-response.dto.js';
import { UpdatePetDto } from './dto/update-pet.dto.js';
import { PetsService } from './pets.service.js';

// El usuario sale siempre del token (`@CurrentUser()`), nunca del body ni de la URL.
@ApiTags('pets')
@ApiBearerAuth()
@ApiUnauthorizedResponse({ type: ProblemDto, description: 'UNAUTHORIZED' })
@UseGuards(JwtAuthGuard)
@Controller('pets')
export class PetsController {
  constructor(private readonly petsService: PetsService) {}

  @Get()
  @ApiOkResponse({ type: PaginatedPetsDto })
  @ApiBadRequestResponse({ type: ProblemDto, description: 'VALIDATION_ERROR' })
  list(
    @CurrentUser() user: AuthenticatedUser,
    @Query() query: PaginationQueryDto,
  ): Promise<Paginated<PetResponseDto>> {
    return this.petsService.list(user.id, query);
  }

  @Post()
  @ApiCreatedResponse({ type: PetResponseDto })
  @ApiBadRequestResponse({ type: ProblemDto, description: 'VALIDATION_ERROR' })
  create(
    @CurrentUser() user: AuthenticatedUser,
    @Body() dto: CreatePetDto,
  ): Promise<PetResponseDto> {
    return this.petsService.create(user.id, dto);
  }

  @Get(':petId')
  @ApiOkResponse({ type: PetResponseDto })
  @ApiNotFoundResponse({ type: ProblemDto, description: 'PET_NOT_FOUND' })
  getOne(
    @CurrentUser() user: AuthenticatedUser,
    @Param('petId') petId: string,
  ): Promise<PetResponseDto> {
    return this.petsService.getOne(user.id, petId);
  }

  @Patch(':petId')
  @ApiOkResponse({ type: PetResponseDto })
  @ApiBadRequestResponse({ type: ProblemDto, description: 'VALIDATION_ERROR' })
  @ApiNotFoundResponse({ type: ProblemDto, description: 'PET_NOT_FOUND' })
  update(
    @CurrentUser() user: AuthenticatedUser,
    @Param('petId') petId: string,
    @Body() dto: UpdatePetDto,
  ): Promise<PetResponseDto> {
    return this.petsService.update(user.id, petId, dto);
  }

  @Delete(':petId')
  @HttpCode(HttpStatus.NO_CONTENT)
  @ApiNoContentResponse()
  @ApiNotFoundResponse({ type: ProblemDto, description: 'PET_NOT_FOUND' })
  remove(
    @CurrentUser() user: AuthenticatedUser,
    @Param('petId') petId: string,
  ): Promise<void> {
    return this.petsService.remove(user.id, petId);
  }
}
