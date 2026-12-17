# AI Assistance Policy for PasswordSafe Contributors

> **The contributor is always the author. AI is a tool, not a co-author.**

AI coding assistants may be used to help write, refactor, test, or document code. What matters
is that *you* understand, own, and stand behind every line in your pull request.

---

## Disclosure

When AI materially contributed to the code or logic of a PR, add an `Assisted-by:` tag to the
pull request description, following the convention established by the Linux kernel project:

```
Assisted-by: AGENT_NAME:MODEL_VERSION
Assisted-by: AGENT_NAME:MODEL_VERSION [TOOL1] [TOOL2]   # if multiple tools were used
```

Examples:

```
Assisted-by: Claude:claude-sonnet-4-6
Assisted-by: GitHub-Copilot:gpt-4o
Assisted-by: Gemini:gemini-2.5-pro
```

Incidental use (brief autocomplete, grammar fixes) does not require disclosure. When in doubt,
disclose. If the exact model version is unavailable, use `unknown`.

---

## Your Responsibilities

These obligations apply to all PRs, and are **heightened** when AI was involved, because AI
tools can be confidently wrong in ways that are not obvious on casual inspection.

**Correctness.** You have read and understood every line. AI tools routinely produce code that
compiles and runs but contains subtle logic errors, edge-case failures, hallucinated API calls,
or resource leaks. You are responsible for catching all of these before submission.

**Security.** PasswordSafe is a security-critical application. AI tools are particularly
unreliable for security-sensitive code and may suggest patterns that are functionally plausible
but cryptographically weak, or introduce subtle vulnerabilities (buffer overruns, use-after-free,
timing side-channels, incorrect crypto API usage). Any AI-assisted code touching cryptography,
authentication, key derivation, or sensitive memory handling must be reviewed with exceptional
care. When in doubt, open a discussion before submitting.

**License and provenance.** AI models may reproduce portions of copyrighted code without
attribution, and some AI tool EULAs affect ownership of generated output. Check your tool's
terms. If generated code closely resembles a known third-party implementation, rewrite it. Your
`Signed-off-by:` certifies that you have the right to submit the code under this project's
license — AI cannot sign off on your behalf.

**Codebase consistency.** AI tools generate code against the broad open-source corpus, not this
codebase. Ensure contributions match PasswordSafe's style, architecture, and conventions as
described in [CONTRIBUTING.md](CONTRIBUTING.md).

**Tests.** AI-generated tests often pass vacuously or miss the cases that matter. Do not submit
tests you cannot explain and defend.

---

## What Is Not Permitted

- Submitting AI-generated code you have not read and understood in full.
- Having an AI agent add a `Signed-off-by:` tag. Only a human may certify the
  [Developer Certificate of Origin](https://developercertificate.org/).
- Bulk AI-generated PRs with minimal human review. If reviewing your PR would take maintainers
  substantially longer than it took you to verify it, it will be closed.

---

## Further Reading

- [Linux kernel AI Coding Assistants policy](https://github.com/torvalds/linux/blob/master/Documentation/process/coding-assistants.rst)
- [Apache Software Foundation AI guidelines](https://www.apache.org/legal/generative-tooling.html)
- [Developer Certificate of Origin](https://developercertificate.org/)
- [PasswordSafe CONTRIBUTING.md](CONTRIBUTING.md)
