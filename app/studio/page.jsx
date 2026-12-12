import { studioMetadata } from "../../lib/metadata.mjs";
import { sharedCoverPrompt } from "../../lib/gate-cover.mjs";
import { submissionOptions } from "../../lib/submissions.mjs";
import Studio from "../../components/Studio";
import styles from "../../components/Studio.module.css";
export const dynamic = "force-dynamic";
export const metadata = studioMetadata;
export default async function Page() {
  return (
    <>
      <div className={"pagehead " + styles.heading}>
        <div className="eyebrow">AI firmware workshop</div>
        <h1>
          Gate Studio<span>.</span>
        </h1>
        <p className="lead">
          Build an ESP32-S3 integration with your own AI assistant. Test it on
          your bench and share it with the rest of us.
        </p>
      </div>
      <Studio
        options={submissionOptions()}
        coverPrompt={await sharedCoverPrompt()}
      />
    </>
  );
}
