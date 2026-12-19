# ADR 0006: report input failures as errors

- **Status:** Accepted
- **Date:** 2026-12-19
- **Relation to earlier decisions:** complements
  [ADR 0001](0001-cpp23-future-direction.md). It is an approved exception to
  parity with v1.3.0 and resolves PD-05.

## Context

v1.3.0 ignores the result of `SendInput` and always logs the action as done
([GO_AUDIT.md](../GO_AUDIT.md#6-pending-decisions), PD-05). Windows can refuse
simulated input, for example when a window with higher privileges has the focus.
The user then believes the session is being kept active when it is not.

## Decision

**A failed simulation is logged as an error, never as done.**

Rules that define it:

1. An action is done only if Windows accepts every event of the move and, if
   enabled, of the key press.
2. On failure, the activity log shows one error line instead of the normal one.
3. If the outward move fails, the key press is skipped.
4. If a key was pressed but its release was not accepted, the app sends the
   release again, so the key does not stay down.
5. The next attempt is one interval later, as after a normal action. There are no
   immediate retries.
6. The status, tray icon and manual switch do not change, and no balloon or
   dialog appears.
7. A pause under ADR 0002 or ADR 0003 is not a failure and is not logged.

### New text

Key `engine.input_failed`. `{code}` is the Windows error code, or 0 when Windows
gives none. The translations should be reviewed by native speakers.

| Language | Text |
|---|---|
| `es` | Error al simular la entrada (código {code}) |
| `en` | Input simulation failed (code {code}) |
| `pt-BR` | Falha ao simular entrada (código {code}) |
| `fr` | Échec de la simulation d'entrée (code {code}) |
| `ja` | 入力のシミュレーションに失敗しました (コード {code}) |
| `zh-CN` | 模拟输入失败（代码 {code}） |
| `ko` | 입력 시뮬레이션 실패 (코드 {code}) |
| `ht` | Simulasyon antre a echwe (kòd {code}) |

## Alternatives considered

| Alternative | Why not |
|---|---|
| Reproduce v1.3.0 | The log is wrong when it matters most |
| Balloon or dialog on failure | Interrupts the user, and could repeat at every interval |
| New "error" status and icon color | Larger visible change, not requested |

## Consequences

- The input interface reports success or an error code.
- The C++ build has 80 strings per language; v1.3.0 has 79.
- Windows may not say why it refused the input. Whether it reports every refusal
  must be verified, because an unreported one would still be logged as done.
- Tests: failure of the outward move, the return and the key press; partly sent
  key; next attempt; text in the 8 languages.
- Errors when saving settings or setting autostart (PD-11) stay open.
- No setting or external contract changes. The Go implementation is not modified.

## Affected components

`core/engine`, `core/i18n`, `core/presentation` and `platform/winput` in the
[architecture proposal](../ARCHITECTURE_PROPOSAL.md).
