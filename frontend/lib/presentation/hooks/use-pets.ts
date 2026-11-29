"use client";

import { useInfiniteQuery, useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import type { CreatePetInput, UpdatePetInput } from "@/lib/domain/entities";
import { useUseCases } from "@/lib/presentation/use-cases-context";

/** Prefix kept so a mutation invalidates every infinite page at once. */
export const PETS_LIST_KEY = ["pets", "list"] as const;
export const petKey = (petId: string) => ["pets", "detail", petId] as const;

export function useInfinitePets(limit = 20) {
  const { pets } = useUseCases();
  return useInfiniteQuery({
    queryKey: [...PETS_LIST_KEY, "infinite", limit] as const,
    queryFn: ({ pageParam }) => pets.list({ page: pageParam, limit }),
    initialPageParam: 1,
    getNextPageParam: (lastPage, allPages) =>
      allPages.length * lastPage.meta.limit < lastPage.meta.total
        ? allPages.length + 1
        : undefined,
    retry: false,
  });
}

export function usePet(petId: string) {
  const { pets } = useUseCases();
  return useQuery({
    queryKey: petKey(petId),
    queryFn: () => pets.get(petId),
    enabled: Boolean(petId),
    retry: false,
  });
}

export function useCreatePet() {
  const { pets } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (input: CreatePetInput) => pets.create(input),
    onSuccess: (pet) => {
      queryClient.setQueryData(petKey(pet.id), pet);
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
    },
  });
}

export function useUpdatePet(petId: string) {
  const { pets } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (input: UpdatePetInput) => pets.update(petId, input),
    onSuccess: (pet) => {
      queryClient.setQueryData(petKey(pet.id), pet);
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
    },
  });
}

export function useDeletePet() {
  const { pets } = useUseCases();
  const queryClient = useQueryClient();

  return useMutation({
    mutationFn: (petId: string) => pets.remove(petId),
    onSuccess: (_result, petId) => {
      queryClient.removeQueries({ queryKey: petKey(petId) });
      queryClient.invalidateQueries({ queryKey: PETS_LIST_KEY });
    },
  });
}
