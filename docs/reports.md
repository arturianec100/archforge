# Report formats

Max 40 lines. Reports are short: no code, no diffs.
Field labels are bold with a colon. Each field line ends with two spaces (line break).

## Task report (max 10 lines)
Used by /implement, /write-tests, /fix-build, /revise.

**Status:** done | partial | blocked  
**Changed:** <file list>  
**Acceptance:** B1 pass|fail, B2 pass|fail, ...  
**Build:** not run  **Tests:** not run  
**Problems:** <one line each, or "none">  
**Questions:** <one line each, or "none">  

"Acceptance" lists the Behavior rule IDs of the module doc that the work covers. For /fix-build
it is "fix applied: yes|no". For /revise it lists the requested changes by number.
Agents do not build or run tests: Build and Tests say "not run" (docs/lifecycle.md: the human does).
