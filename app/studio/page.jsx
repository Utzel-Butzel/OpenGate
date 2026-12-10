import Studio from "../../components/Studio";
export const dynamic = "force-dynamic";
export const metadata = { title: "Gate Studio" };
export default function Page() {
  return (
    <>
      <div className="pagehead">
        <div className="eyebrow">AI firmware workshop</div>
        <h1>
          Gate Studio<span>.</span>
        </h1>
        <p className="lead">
          Describe the device on your bench. Work through the details with the
          assistant, review the firmware, then propose it on GitHub.
        </p>
      </div>
      <Studio
        aiReady={Boolean(
          process.env.OPENAI_API_KEY && process.env.OPENGATE_STUDIO_KEY,
        )}
        prReady={Boolean(
          process.env.GITHUB_TOKEN && process.env.OPENGATE_STUDIO_KEY,
        )}
      />
    </>
  );
}
