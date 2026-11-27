import type { PetEntity } from '../pet.entity.js';
import { toPetResponse } from './pet-response.dto.js';

const pet: PetEntity = {
  id: 'pet-1',
  userId: 'user-1',
  name: 'Michi',
  species: 'cat',
  breed: 'Siamés',
  birthDate: new Date('2021-03-04T00:00:00.000Z'),
  photoUrl: 'https://example.com/michi.jpg',
  deviceId: 'dev-1',
  createdAt: new Date('2026-11-23T14:31:09.123Z'),
  updatedAt: new Date('2026-11-24T08:00:00.000Z'),
};

describe('toPetResponse', () => {
  it('convierte la entidad al modelo Pet del contrato', () => {
    expect(toPetResponse(pet)).toEqual({
      id: 'pet-1',
      name: 'Michi',
      species: 'cat',
      breed: 'Siamés',
      birthDate: '2021-03-04',
      photoUrl: 'https://example.com/michi.jpg',
      deviceId: 'dev-1',
      createdAt: '2026-11-23T14:31:09.123Z',
      updatedAt: '2026-11-24T08:00:00.000Z',
    });
  });

  it('no expone userId', () => {
    expect(toPetResponse(pet)).not.toHaveProperty('userId');
  });

  it('conserva los null de los campos opcionales', () => {
    const response = toPetResponse({
      ...pet,
      breed: null,
      birthDate: null,
      photoUrl: null,
      deviceId: null,
    });

    expect(response).toMatchObject({
      breed: null,
      birthDate: null,
      photoUrl: null,
      deviceId: null,
    });
  });
});
