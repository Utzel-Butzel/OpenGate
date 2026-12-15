"use client";
import { useState } from "react";
import GateCard from "./GateCard";
const normalize = (text) => text.toLowerCase().replace(/[^\p{L}\p{N}]+/gu, "");

export default function Library({ gates }) {
  const [query, setQuery] = useState(""),
    [category, setCategory] = useState("All categories"),
    [technology, setTechnology] = useState("");
  const categories = [
    "All categories",
    ...new Set(gates.map((g) => g.category)),
  ];
  const technologies = [...new Set(gates.flatMap(g => g.technologies.map(t => t.label)))].sort();
  // Match a full technology name like IPP without also finding “shipping”.
  const search = normalize(query);
  const exactTechnology = technologies.find(label => normalize(label) === search);
  const terms = query.trim().split(/\s+/).map(normalize).filter(Boolean);
  const found = gates
    .filter((gate) => category === categories[0] || gate.category === category)
    .filter((gate) => !technology || gate.technologies.some(t => t.label === technology))
    .flatMap((gate) => (gate.devices ?? [gate]).map(({ name: title, cover }) => ({ gate, title, cover })))
    .filter(({ gate, title }) => {
      if (!terms.length) return true;
      const labels = gate.technologies.map(t => t.label);
      if (exactTechnology) return labels.includes(exactTechnology);
      const fields = [title, gate.name, gate.category, gate.summary, gate.hardware, ...labels].map(normalize);
      return terms.every(term => fields.some(field => field.includes(term)));
    })
    .sort((a, b) => a.title.localeCompare(b.title, "en", { numeric: true }));
  return (
    <section>
      <div className="filters">
        <input
          type="search"
          aria-label="Search devices and Gates"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
          placeholder="Search devices or technologies"
        />
        <select
          aria-label="Category"
          value={category}
          onChange={(e) => setCategory(e.target.value)}
        >
          {categories.map((c) => (
            <option key={c}>{c}</option>
          ))}
        </select>
        <select
          aria-label="Technology"
          value={technology}
          onChange={(e) => setTechnology(e.target.value)}
        >
          <option value="">All technologies</option>
          {technologies.map(label => <option key={label}>{label}</option>)}
        </select>
      </div>
      {found.length ? (
        <div className="grid gate-library-grid">
          {found.map(({ gate, title, cover }) => (
            <GateCard key={gate.id + "/" + title} gate={gate} title={title} cover={cover} />
          ))}
        </div>
      ) : <p role="status">No Gates match your search.</p>}
    </section>
  );
}
