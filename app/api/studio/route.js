import { conversationSchema } from "../../../lib/schema.mjs";
import {
  requireStudio,
  generateTurn,
  failure,
  readBody,
  RequestError,
} from "../../../lib/studio.mjs";
export const maxDuration = 150;
export async function POST(request) {
  try {
    requireStudio(request);
    const messages = conversationSchema.parse(
      (await readBody(request)).messages,
    );
    if (messages.at(-1).role !== "user")
      throw new RequestError(400, "A user message is required.");
    return Response.json(await generateTurn(messages));
  } catch (error) {
    return failure(error);
  }
}
