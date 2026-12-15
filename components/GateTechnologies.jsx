import { technologyIcons } from "./technology-icons.mjs";

export function Icon({ label }) {
  return (
    <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor"
      strokeWidth="1.9" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">
      <path d={technologyIcons[label]} />
    </svg>
  );
}

export function TechnologyBadges({ technologies }) {
  if (!technologies.length) return null;
  return (
    <ul className="technology-badges" aria-label="Technologies">
      {technologies.map(({ label, qualifier }) => (
        <li key={label}>
          <Icon label={label} />
          {label}{qualifier && ` · ${qualifier}`}
        </li>
      ))}
    </ul>
  );
}

export function GateSidebar({ connection, technologies }) {
  if (!connection && !technologies.length) return null;
  const services = technologies.filter(t => t.label !== connection?.label);
  const wifi = services.some(t => t.label === "Wi-Fi");
  const bluetooth = services.some(t => t.label === "Bluetooth LE" || t.label === "BLE MIDI");
  return (
    <aside className="gate-sidebar" aria-label="Gate connections">
      {connection && (
        <div className="gate-connection">
          <h2>
            <span><Icon label={connection.label} />{connection.label}</span>
            {wifi && (
              <>
                <span className="connection-arrow">→</span>
                <span><Icon label="Wi-Fi" />Wi-Fi{bluetooth && " + BLE"}</span>
              </>
            )}
          </h2>
          <p>{connection.description}</p>
        </div>
      )}
      {services.length > 0 && (
        <div className="gate-services">
          <h2>What you can do</h2>
          <dl className="technology-details">
            {services.map(({ label, description, qualifier }) => (
              <div key={label}>
                <dt>
                  <Icon label={label} />
                  {label === "REST API" ? <a href="#rest-api">{label}</a> : label}
                </dt>
                <dd>{qualifier && <strong>{qualifier} · </strong>}{description}</dd>
              </div>
            ))}
          </dl>
        </div>
      )}
    </aside>
  );
}
