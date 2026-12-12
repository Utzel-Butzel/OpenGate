import {
  receiveSubmission,
  submissionOptions,
} from "../../../lib/submissions.mjs";
import { failure } from "../../../lib/studio.mjs";

export const maxDuration = 360;
export function GET() {
  return Response.json(submissionOptions(), {
    headers: { "Cache-Control": "no-store" },
  });
}
export async function POST(request) {
  try {
    return Response.json(await receiveSubmission(request));
  } catch (error) {
    return failure(error);
  }
}
