# Models are chosen per task at runtime

Which models exist depends on the account, its organisation's policy and the date, so a named default can be missing or forbidden. The app names no model: for each role it chooses from the Copilot model list using what the list reports (policy state, category, price tier, tool support).

A user may still pick a model in Settings. If it is unavailable, the app falls back to automatic choice and says so. If a chosen model fails as unavailable, the next candidate is tried, and finally the Copilot CLI's own default.

The cost is that two machines, or two weeks, may use different models. Each Trace records the model actually used.
