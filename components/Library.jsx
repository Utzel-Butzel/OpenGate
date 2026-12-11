"use client";
import { useState } from "react";
import GateCard from "./GateCard";
const normalize = (text) => text.toLowerCase().replace(/[^\p{L}\p{N}]+/gu, "");

export default function Library({ gates }) {
  const [query, setQuery] = useState(""),
    [category, setCategory] = useState("All categories");
  const categories = [
    "All categories",
    ...new Set(gates.map((g) => g.category)),
  ];
  const terms = query.trim().split(/\s+/).map(normalize).filter(Boolean);
  const found = gates
    .filter((gate) => category === categories[0] || gate.category === category)
    .flatMap((gate) => (gate.devices ?? [gate]).map(({ name: title, cover }) => ({ gate, title, cover })))
    .filter(({ gate, title }) => {
      const fields = [title, gate.name, gate.category, gate.summary, gate.hardware].map(normalize);
      return terms.every((term) => fields.some((field) => field.includes(term)));
    })
    .sort((a, b) => a.title.localeCompare(b.title, "en", { numeric: true }));
  return (
    <section>
      <div className="filters">
        <label>
          Search devices and Gates
          <input
            type="search"
            value={query}
            onChange={(e) => setQuery(e.target.value)}
            placeholder="Search by device or function"
          />
        </label>
        <label>
          Category
          <select
            aria-label="Category"
            value={category}
            onChange={(e) => setCategory(e.target.value)}
          >
            {categories.map((c) => (
              <option key={c}>{c}</option>
            ))}
          </select>
        </label>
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
