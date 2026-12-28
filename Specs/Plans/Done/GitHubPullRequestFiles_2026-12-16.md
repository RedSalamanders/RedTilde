# Open Markdown changed in GitHub pull requests

Status **DONE**

Owning contracts are [Architecture](../../Core/Core_Architecture.md), [File safety](../../Core/Core_FileSafety.md),
and [Markdown editing](../../Editor/Editor_Markdown.md).

- [x] Accept pull-request URLs in Open GitHub and show the changed Markdown paths in a separate Files section.
- [x] Open the exact GitHub blob reported for each file, including the previous contents of a removed Markdown file.
- [x] Verify pagination, read-through editing, request identity, and ordinary repository opening with the hidden GitHub tests.
- [x] Update the user guide, capability record, and changelog fragment.

The x64 Debug affected run passed all eleven selected scopes. `Editor.WorkspaceGitHubPullRequestFiles` exercised private
access with test credentials, a two-page file response, exact blob opens, an empty result, and separate Files sections
for two pull requests from the same repository.
