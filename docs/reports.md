# Report formats

Max 40 lines. Reports are short: no code, no diffs.
Field labels are bold with a colon. Each field line ends with two spaces (line break).

## Task report (max 10 lines)
Used by /implement, /write-tests, /fix-build, /revise, /plan-stage, /prepare-stage, /close-stage.

**Status:** done | partial | blocked  
**Changed:** <file list>  
**Acceptance:** 1 pass|fail, 2 pass|fail, ...  
**Build:** not run  **Tests:** not run  
**Problems:** <one line each, or "none">  
**Questions:** <one line each, or "none">  

"Acceptance" lists the task's acceptance criteria. For /fix-build it is
"fix applied: yes|no". For /revise it lists the requested changes by number.
For /prepare-stage it lists one entry per task; for /plan-stage and /close-stage one
entry per action. For /plan-stage, /prepare-stage and /close-stage Build and Tests are "n/a".
Agents do not build or run tests: Build and Tests say "not run" (docs/lifecycle.md: the human does).

## Review report (max 15 lines)
Used by /review-task.

**Verdict:** accept | fix needed  
**Criteria:** 1 pass|fail, 2 pass|fail, ...  
**Files outside "Touch":** <list or "none">  
**Violations:** <file:line, rule, one line each, or "none">  
**Missing tests:** <one line each, or "none">  
