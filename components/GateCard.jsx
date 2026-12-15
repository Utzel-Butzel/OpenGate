import Link from "next/link";
import Arrow from "./Arrow";
import GateCover from "./GateCover";
import GateMarkdown from "./GateMarkdown";
import { TechnologyBadges } from "./GateTechnologies";

export default function GateCard({ gate, title = gate.name, cover = gate.cover }) {
  return (
    <article className="card">
      <GateCover
        cover={cover}
        sizes="(max-width: 750px) 88vw, (max-width: 1023px) 42vw, (max-width: 1280px) 21vw, 245px"
      />
      <h3>{title}</h3>
      <p><GateMarkdown inline>{gate.summary}</GateMarkdown></p>
      <TechnologyBadges technologies={gate.technologies} />
      <Link
        className="gate-link"
        href={"/gates/" + gate.id}
        aria-label={title === gate.name ? `View ${gate.name}` : `View ${gate.name} for ${title}`}
      >
        {title === gate.name ? "View Gate" : gate.name} <Arrow />
      </Link>
    </article>
  );
}
