import { Suspense } from "react";
import { PetDetail } from "./pet-detail";

interface PetDetailPageProps {
  params: Promise<{ petId: string }>;
}

async function PetDetailContent({ params }: PetDetailPageProps) {
  const { petId } = await params;
  return <PetDetail petId={petId} />;
}

export default function PetDetailPage(props: PetDetailPageProps) {
  return (
    <Suspense fallback={null}>
      <PetDetailContent {...props} />
    </Suspense>
  );
}
