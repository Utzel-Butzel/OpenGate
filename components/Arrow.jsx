export default function Arrow({ external = false }) {
  return (
    <svg className={external ? "link-arrow external" : "link-arrow"} viewBox="0 0 16 16" width="16" height="16" aria-hidden="true">
      <path className="arrow-shaft" d="M2 8h11" />
      <path className="arrow-tip" d="m5 3 5 5-5 5" />
    </svg>
  );
}
