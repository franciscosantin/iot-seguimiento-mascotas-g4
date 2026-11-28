import { Module } from '@nestjs/common';
import { PetsModule } from '../pets/pets.module.js';
import { DevicesController } from './devices.controller.js';
import { DevicesService } from './devices.service.js';
import { PairingCodesController } from './pairing-codes.controller.js';
import { PairingCodesRepository } from './pairing-codes.repository.js';
import { PetDeviceController } from './pet-device.controller.js';

@Module({
  imports: [PetsModule],
  controllers: [PairingCodesController, DevicesController, PetDeviceController],
  providers: [DevicesService, PairingCodesRepository],
})
export class DevicesModule {}
