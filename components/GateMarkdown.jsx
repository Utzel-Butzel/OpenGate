import Markdown from "markdown-to-jsx/react";

const options = {
  disableParsingRawHTML: true,
  forceBlock: true,
  forceWrapper: true,
  wrapperProps: { className: "gate-guide" },
  overrides: { h2: "h3" },
};

const inlineOptions = { disableParsingRawHTML: true, forceInline: true };

export default function GateMarkdown({ children, inline = false }) {
  return <Markdown options={inline ? inlineOptions : options}>{children}</Markdown>;
}
