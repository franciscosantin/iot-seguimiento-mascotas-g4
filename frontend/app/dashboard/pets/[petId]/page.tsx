import { PetDetail } from "./pet-detail";

export default async function PetDetailPage({
  params,
}: {
  params: Promise<{ petId: string }>;
}) {
  const { petId } = await params;
  return <PetDetail petId={petId} />;
}
