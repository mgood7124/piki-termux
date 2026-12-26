# Kilo CLI source reference and request-efficiency guide

This document records the upstream implementation to study when improving
piki's request efficiency. Kilo CLI is a reference implementation, not a
runtime dependency: piki remains a small C99/Termux-friendly client and does
not vendor the TypeScript application.

## Upstream source

- Repository: https://github.com/Kilo-Org/kilocode
- CLI documentation: https://kilo.ai/docs/code-with-ai/platforms/cli
- CLI package overview: https://github.com/Kilo-Org/kilocode/tree/main/packages/opencode
- Upstream source snapshot consulted: `d196899fa11beb68db81af6a7cb909f3dee94d73`
- License: MIT (check the upstream license and file headers before adapting code).

The upstream README says new feature pull requests should target `v2`;
`main` is for maintenance fixes to the current release. The links below
point at the current source tree for convenient reading; compare against
`v2` before treating any implementation detail as the future direction.

## High-value source files

| Topic | Kilo source | What to learn |
|---|---|---|
| Prompt assembly and stable cache prefixes | [session/prompt.ts](https://github.com/Kilo-Org/kilocode/blob/main/packages/opencode/src/session/prompt.ts) | Keep stable instructions and injected memory byte-for-byte stable across turns; avoid rebuilding dynamic prompt blocks that invalidate provider prefix caches. |
| Kilo prompt/memory cache pinning | [kilocode/session/prompt.ts](https://github.com/Kilo-Org/kilocode/blob/main/packages/opencode/src/kilocode/session/prompt.ts) | Pin session memory at session start rather than rereading/reordering it on every request. |
| Context compaction | [session/compaction.ts](https://github.com/Kilo-Org/kilocode/blob/main/packages/core/src/session/compaction.ts) | Decide when compaction is actually needed and preserve recent conversation state. |
| Chunked compaction and bounded tool output | [compaction-chunks.ts](https://github.com/Kilo-Org/kilocode/blob/main/packages/opencode/src/kilocode/session/compaction-chunks.ts) | Estimate context conservatively, summarize large histories in chunks, and cap tool output included in compaction transcripts. |
| Tool output truncation | [tool/truncate.ts](https://github.com/Kilo-Org/kilocode/blob/main/packages/opencode/src/tool/truncate.ts) | Keep large tool output from dominating later prompts; retain a recoverable path to the complete output. |
| Provider request options and prompt cache keys | [LLM package guide](https://github.com/Kilo-Org/kilocode/blob/main/packages/llm/README.md) | Use typed provider-specific options when supported (for example OpenAI prompt-cache keys), and avoid sending unsupported fields to other providers. |
| Session request orchestration | [session/prompt.ts](https://github.com/Kilo-Org/kilocode/blob/main/packages/opencode/src/session/prompt.ts) | Separate message history, system instructions, tools, and provider-specific request setup. |

## Rules to apply in piki

1. **Preserve stable prefixes.** Keep the system prompt, tool schemas, and older unchanged messages stable and in the same order. Do not inject timestamps, random IDs, or changing status text into the system prompt. This can help providers that offer automatic prefix/prompt caching; caching availability and billing are provider-dependent.
2. **Do not make hidden model calls.** Automatic compaction stays off by default. Compact only on explicit request or when a measured context limit requires it, and count every inference request.
3. **Bound repeated tool output.** Agent tool results are resent on each subsequent tool round. Keep oversized results bounded, disclose omissions, and make it possible to rerun a narrower read/search. piki now keeps the first 3,000 and last 1,000 characters of each tool result in the agent transcript when it exceeds 4,000 characters.
4. **Budget the whole request.** Count system text, message roles/content, tool schemas, tool-call arguments, and reserved output tokens. The current piki byte-based estimate is approximate; leave headroom because bytes-per-token varies by language and model.
5. **Avoid speculative provider flags.** Add cache keys, cache-control fields, or token-budget parameters only for providers that document them. Do not assume an OpenAI option is valid for OpenRouter, Kilo Gateway, or arbitrary OpenAI-compatible servers.
6. **Measure before adding complexity.** Compare prompt tokens, completion tokens, reasoning tokens, request count, and response latency for the same task. Prefer changes that reduce repeated prompt tokens or unnecessary inference calls without losing needed context.

## piki implementation map

- Request body and provider handling: `src/api.c`
- Provider configuration and model defaults: `src/config.c`, `src/config.h`
- Conversation window and history limits: `src/chat.c`, `src/chat.h`
- Agent loop, tool transcript, and request accounting: `src/main.c`
- Tool schemas and local tool execution: `src/tools.c`
- Request counters and token usage: `token_usage` in `src/api.h`

The upstream project is substantially larger and written in TypeScript. Port
small, independently testable ideas rather than copying its framework or
assuming its provider abstractions map directly onto piki's C implementation.
