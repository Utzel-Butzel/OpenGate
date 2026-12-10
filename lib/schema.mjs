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
  testPlan: z.string().trim().min(12).max(3000),
});
export const proposalSchema = z.strictObject({
  gate: gateSchema,
  source: z.string().min(65).max(32000),
});
export const turnSchema = z.strictObject({
  reply: z.string().min(1).max(5000),
  proposal: proposalSchema.nullable(),
});
export const conversationSchema = z
  .array(
    z.strictObject({
      role: z.enum(["user", "assistant"]),
      content: z.string().trim().min(1).max(40000),
    }),
  )
  .min(1)
  .max(32);
