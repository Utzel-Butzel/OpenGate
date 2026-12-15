import { z } from "zod";
export const gateSchema = z.strictObject({
  id: z
    .string()
    .regex(/^[a-z][a-z0-9]*(?:-[a-z0-9]+)*$/)
    .max(64),
  name: z.string().trim().min(2).max(64),
  category: z.string().trim().min(2).max(40),
  summary: z.string().trim().min(12).max(240),
  hardware: z.string().trim().min(4).max(240),
  version: z.string().regex(/^\d{1,3}\.\d{1,3}\.\d{1,3}$/),
  instructions: z.string().trim().min(12).max(4000),
  restApi: z.string().trim().min(12).max(3000).optional()
    .describe("For Gates serving a web page, document the local REST endpoints, JSON responses and a curl example in Markdown."),
  testPlan: z.string().trim().min(12).max(3000),
});
export const proposalSchema = z.strictObject({
  gate: gateSchema,
  source: z.string().min(65).max(32000),
});

// Public display names are opt-in and separate from imported draft metadata.
export const creditSchema = z
  .string()
  .trim()
  .min(1)
  .max(64)
  .regex(
    /^[\p{L}\p{N}][\p{L}\p{M}\p{N} ._’'-]*$/u,
    "Enter a name or alias without links or @ mentions.",
  );
