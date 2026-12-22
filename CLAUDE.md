@AGENTS.md

## Model and effort estimates

Whenever you create a plan, add a plan step, or start implementing something, state the recommended model and effort level for it, with a one-line reason. Put it in PLAN.md's milestones table (§7) or in your reply. It is a recommendation; the user decides whether to switch.

| Work type | Model / effort |
| --- | --- |
| Doc and log upkeep, renames, lint fixes, ticking milestones | Haiku / low |
| Well-specified code (parsers, plumbing, scripts), parameter sweeps, running and reading the bench | Sonnet / medium |
| Correctness-critical algorithm code (feasibility, incremental deltas, validity checks), debugging wrong scores | Opus / high |
| Open-ended ideation, redesigning the search, diagnosing why a test family scores low | Opus / xhigh |

### Delegating to project subagents (U-9)

`.claude/agents/` defines one subagent per rubric row, with its model and effort fixed in the frontmatter:

| Agent | Model / effort | Delegate |
| --- | --- | --- |
| `doc-keeper` | Haiku / low | Mechanical doc edits whose content is already decided |
| `bench-runner` | Sonnet / medium | Generator, bench, scripts, parameter sweeps, running and reading the bench |
| `solver-dev` | Opus / high | Self-contained, well-specified solver changes and debugging in `main.cpp` |

- When a task matches a row and is **self-contained** (it can be fully specified in the prompt), delegate it to that agent instead of doing it in the main session. Give the agent a complete spec: it starts without this conversation's context.
- Keep in the main session: discussion with the user, open-ended ideation and redesign (Opus / xhigh), and small edits in the middle of a discussion, where re-reading the context would cost more than it saves.
- The main session checks the agent's report, relays what matters to the user, and handles commits (agents never commit).
- `scripts/cost.py` counts subagent transcripts, so a `mark` / `since` pair around the delegation captures the agent's cost.

Track what each milestone or task actually used with `scripts/cost.py`:

- Run `python scripts/cost.py mark <name>` when starting.
- When done, run `python scripts/cost.py since <name> --row "<task>"`.
- Record the result in COST.md: the "Milestones" table or "Other tasks".
- Note when the actual model or effort differed from the estimate.
- **After every COST.md entry** (Milestones or Other tasks), refresh the "Total" section yourself: run `python scripts/cost.py --all` and update the dollar figure, the Opus/Sonnet/Haiku split, the request count and the date/milestone in that paragraph. Don't leave it for the user.

The script reads the transcripts itself, so don't ask the user for `/cost` readings.

Move up a level if a step fails twice or touches the "Hard rules" in AGENTS.md. Only suggest max effort or a costlier model when there's a clear reason, and say why.
