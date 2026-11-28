"use client";

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { petRepository } from "@/lib/container";
import type { CreatePetInput, UpdatePetInput } from "@/lib/entities";
import { createPetUseCases } from "@/lib/use-cases/pets";

const petUseCases = createPetUseCases(petRepository);

export const PETS_LIST_KEY = ["pets", "list"] as const;
export const petKey = (petId: string) => ["pets", "detail", petId] as const;

export function usePets() {
  return useQuery({
    queryKey: PETS_LIST_KEY,
    queryFn: () => petUseCases.list(),
    retry: false,
  });
}

export function usePet(petId: string) {
  return useQuery({
    queryKey: petKey(petId),
    queryFn: () => petUseCases.get(petId),
    enabled: Boolean(petId),
    retry: false,
  });
}

export function useCreatePet() {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (input: CreatePetInput) => petUseCases.create(input),
    onSuccess: (pet) => {
      queryClient.setQueryData(petKey(pet.id), pet);
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
    },
  });
}

export function useUpdatePet(petId: string) {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (input: UpdatePetInput) => petUseCases.update(petId, input),
    onSuccess: (pet) => {
      queryClient.setQueryData(petKey(pet.id), pet);
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
    },
  });
}

export function useDeletePet() {
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (petId: string) => petUseCases.remove(petId),
    onSuccess: (_result, petId) => {
      queryClient.removeQueries({ queryKey: petKey(petId) });
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
    },
  });
}
