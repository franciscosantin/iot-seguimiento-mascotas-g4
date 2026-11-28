import { ApiProperty } from '@nestjs/swagger';
import type { Device as OvenbirdDevice } from '@ovenbird/node';

/** Modelo `Device` del contrato de interoperabilidad. */
export class DeviceResponseDto {
  @ApiProperty({ example: 'a60cb42e-7585-4023-b570-c1ca6588ba8a' })
  deviceId: string;

  @ApiProperty({ example: 'Unidad 01' })
  name: string;

  @ApiProperty({ example: 'ob.lora.unit' })
  productId: string;

  @ApiProperty({ example: true })
  online: boolean;

  @ApiProperty({
    type: String,
    nullable: true,
    example: '2026-11-27T21:28:17.943Z',
  })
  lastSeenAt: string | null;

  @ApiProperty({
    type: String,
    nullable: true,
    description: 'ID de la mascota vinculada, o null si está libre',
  })
  petId: string | null;
}

export function toDeviceResponse(
  device: OvenbirdDevice,
  petId: string | null,
): DeviceResponseDto {
  return {
    deviceId: device.deviceId,
    name: device.name,
    productId: device.productId,
    online: device.online,
    lastSeenAt: device.lastSeenAt ? device.lastSeenAt.toISOString() : null,
    petId,
  };
}
