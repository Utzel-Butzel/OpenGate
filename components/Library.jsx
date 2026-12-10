"use client";
import { useState } from "react";
import GateCard from "./GateCard";
export default function Library({ gates }) {
  const [query, setQuery] = useState(""),
    [category, setCategory] = useState("All categories");
  const categories = [
    "All categories",
    ...new Set(gates.map((g) => g.category)),
  ];
  const found = gates.filter(
    (g) =>
      (category === categories[0] || g.category === category) &&
      [g.name, g.summary, g.hardware]
        .join(" ")
        .toLowerCase()
        .includes(query.toLowerCase()),
  );
  return (
    <section>
      <div className="filters">
        <label>
          Search Gates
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
      <div className="grid">
        {found.map((g) => (
          <GateCard key={g.id} gate={g} />
        ))}
      </div>
      {!found.length && <p>No Gates match your search.</p>}
    </section>
  );
}
