# Working on TalkieTalkie Duo

Rules for everyone, written so that several agents can work at the same time.

## Keep it simple

- Smallest thing that meets the issue's "Done when". No options, layers or features nobody asked for.
- One component, one job. If a change needs a second component, the contract is probably wrong: say so in the issue.
- Text for users is plain English. No jargon on the first screen of the README or wizard.

## Take an issue

1. Choose an open issue whose **Depends on** issues are all closed. Check that nobody has it:
   ```bash
   git fetch --prune && git ls-remote --heads origin "*/<number>-*"
   ```
2. Work in your own worktree, never in someone else's folder:
   ```bash
   git worktree add ../talkietalkie-duo-<number> -b feat/<number>-short-name origin/dev
   ```
3. Claim it by pushing the branch at once and commenting on the issue:
   ```bash
   git push -u origin feat/<number>-short-name
   gh issue comment <number> --body "Working on this in feat/<number>-short-name"
   ```
   If the push says "Everything up-to-date", someone else was faster. Pick another issue.

Branch prefixes: `feat/`, `fix/`, `docs/`, `spike/`, `chore/`. Exactly one issue per branch.

## Stay in your lane

- Edit only the paths under **Owns** in the issue. That is what makes parallel work safe.
- Contracts are shared: the headers in `firmware/components/*/include/` and `docs/PROTOCOL.md`. To change one, open a small separate issue and PR first. Do not slip it into a feature.
- Components do not reach into each other. They use the public headers only.
- Found something else that is broken? Open an issue, do not fix it on the side.

## Finish

1. Commits start with the issue number: `8: Reject frames with a wrong tag`.
2. `git fetch && git merge origin/dev`, then build and test again.
3. Open a PR **to `dev`**. Show how each "Done when" point was checked. Hardware checks that did not happen are listed as open, never assumed.
4. CI green and every point done: merge with a merge commit.
5. Close the issue with a link to the PR. GitHub does not do this for PRs to `dev`.
6. Remove the worktree and the branch.

`needs-hardware`: prepare everything, then ask the maintainer for the test on real boards. The issue stays open until the result is in.
`needs-maintainer`: only a person can finish it.

## Branches

| Branch | Meaning | Changes by |
|---|---|---|
| `main` | Works, public face of the project | PR from `dev` only, when the maintainer says it is good |
| `dev` | Next state, always builds | PR from an issue branch |

Never force-push `main` or `dev`.

## Never

- Commit Wi-Fi names, passwords, secrets, device addresses, real voices or personal data. This repository is public.
- Log secrets or passwords, not even partly.
- Enable flash encryption or secure boot. Both burn fuses in the user's chip for good.
- Trust a length that came from outside. Check it before allocating or copying.
