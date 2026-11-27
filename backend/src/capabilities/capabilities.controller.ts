import { Controller, Get } from '@nestjs/common';
import { ApiOkResponse, ApiTags } from '@nestjs/swagger';
import { CapabilitiesResponseDto } from './capabilities-response.dto.js';

@ApiTags('capabilities')
@Controller('capabilities')
export class CapabilitiesController {
  @Get()
  @ApiOkResponse({ type: CapabilitiesResponseDto })
  getCapabilities(): CapabilitiesResponseDto {
    return { apiVersion: '1', variants: ['find-and-guide'] };
  }
}
