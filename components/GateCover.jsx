import Image from "next/image";

export default function GateCover({
  cover,
  loading,
  className = "gate-photo",
  sizes = "(max-width: 750px) 88vw, (max-width: 1280px) 42vw, 530px",
}) {
  if (!cover) return null;
  return (
    <Image
      className={className}
      src={cover.src}
      loading={loading}
      alt={cover.product + " on a white background (AI-generated illustration)"}
      width={1024}
      height={1024}
      sizes={sizes}
    />
  );
}
