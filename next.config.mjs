export default {
  outputFileTracingIncludes: {
    "/api/pulls": ["./design/gate-cover-prompts.md"],
    "/*": ["./gates/**/*.{json,ini,cpp}", "./gates/*/esphome.yaml", "./gates/*/requirements.txt", "./public/firmware/**/*", "./public/images/gates/**/*.{webp,json}"],
  },
  devIndicators: false,
};
