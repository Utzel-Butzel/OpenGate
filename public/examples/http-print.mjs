// One request per click. A network error can mean partial or complete output.
export async function printRaw(host, key, job) {
  const localName = /^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.local$/i.test(host);
  const parts = host.split(".");
  const [a, b] = parts.map(Number);
  const privateIp = parts.length === 4 &&
    parts.every(p => /^(0|[1-9]\d{0,2})$/.test(p) && Number(p) <= 255) &&
    (a === 10 || (a === 192 && b === 168) || (a === 172 && b >= 16 && b <= 31));
  if (!privateIp && !localName) throw Error("Enter a private IPv4 address or a .local name without a port.");
  if (!/^[0-9a-f]{32}$/.test(key)) throw Error("Copy the 32-character key from the Gate’s setup page.");
  if (!(job instanceof Uint8Array || job instanceof Blob)) throw Error("Expected printer-ready bytes.");
  const length = job.size ?? job.byteLength;
  if (!length || length > 16 * 1024 * 1024) throw Error("Select a non-empty job up to 16 MiB.");

  const response = await fetch(`http://${host}:8080/api/print/raw`, {
    method: "POST",
    headers: { "Content-Type": "application/octet-stream", "X-OpenGate-Key": key },
    body: job,
    credentials: "omit",
    redirect: "error",
    referrerPolicy: "no-referrer",
    signal: AbortSignal.timeout(310000),
  });
  const result = await response.json();
  if (response.status !== 200 || result.transferred !== true) {
    throw Error(({
      403: "Check the app origin and key.",
      409: "Another job is active.",
      502: "USB transfer failed.",
      503: "Check the printer and paper.",
    })[response.status] ?? `Transfer not confirmed (HTTP ${response.status}).`);
  }
}
