import { requireStudio, failure, readBody } from "../../../lib/studio.mjs";
import { submitGate } from "../../../lib/pulls.mjs";
export const maxDuration = 360;
export async function POST(request) {
  try {
    requireStudio(request);
    return Response.json(await submitGate(await readBody(request)));
  } catch (error) {
    return failure(error);
  }
}
