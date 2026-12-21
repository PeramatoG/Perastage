# GDTF Download

Use **Tools → Download GDTF** to find and download fixture profiles from GDTF Share. Online catalog loading and downloads require a GDTF Share account and an Internet connection.

**Selected GDTF** shows manufacturer, fixture and DMX mode. Select a row to see its **Revision ID** in the details panel. The save dialog opens after the transfer so it can suggest the name sent by GDTF Share. If the server supplies no usable filename, Perastage suggests a readable name from the manufacturer and model.

**Model File** shows the package name independently of internal storage. Changing modes leaves the package intact. MVR export uses portable filenames and adds a suffix when names collide. Keep a PSTG to retain the original names and revision information even when exporting without extended UserData.

In **Resolve GDTF source conflicts**, scroll to review long lists. The application log records the catalog source and matching decisions. With inference enabled outside strict matching, a matching manufacturer, FixtureTypeID, model identity, declared short name, mode and footprint can identify a revision to download for validation. The downloaded profile must still pass the full model and compatibility checks.

In **Preferences → GDTF**, choose the revision priority, matching strictness, review behavior and detail level. The latest compatible revision is preferred by default. Manufacturer-only searches exclude unknown uploaders. An equal channel count alone does not establish mode compatibility. The temporary catalog is usable offline for less than 24 hours. Profiles saved in projects or libraries do not expire.

By default, saving the project remembers explicitly confirmed, validated single-mode replacements in the fixture dictionary. Conflicting bindings are left unchanged. This option can be disabled. Powered by [GDTF](https://gdtf-share.com/).

## Find a profile

1. Open **Tools → Download GDTF**. A usable cached catalog opens immediately; without one, sign in to load the catalog. Cancelling initial sign-in cancels the operation.
2. Search by manufacturer, fixture, UUID, revision or DMX mode name. All search words must match, in any order; Manufacturer and Fixture filters narrow the results.
3. Select a revision and review its creator, dates, size, identifiers and DMX modes with channel footprints before downloading.
4. Download the selected profile and check the fixture's definition and mode in your project or dictionary.

## Cached and offline browsing

A fresh catalog is reused for two hours. Stale cached data refreshes in the background while browsing remains available; a failed refresh keeps cached results usable. Cached browsing works offline without sign-in. Downloads require online authentication and wait for an active refresh to finish.

A failed or cancelled download preserves an existing destination profile.

## Credentials and local profiles

Passwords use the operating system's secure credential store when available. If the runtime store is unavailable, Perastage warns you and can use credentials for the current operation without persisting the password. You may need to enter it again in a later session. The username may be remembered as a sign-in hint.

Use **Tools → Edit dictionaries** to manage profile mappings and **Tools → Open user library folder** to find local content. See [credential troubleshooting](troubleshooting.md#gdtf-share-credentials) if passwords are not retained.

## Resolve profiles during an MVR import

Keep using the MVR/App/Download source dialog. Choosing Download opens the import
queue with safe catalog suggestions and available MVR or application fallbacks.
Select a row to inspect ranked revisions and compatibility warnings. You can
change successful rows too. **OK** remains enabled while the queue is idle: it
processes pending selections and closes when they finish. During analysis and
downloads it is disabled. New failures or unresolved choices keep the queue open
for review. There is no separate Apply button. Accepted choices apply to every
instance of that fixture type.

Choosing **Download** requests a repository file when there is an unambiguous
model match, even if the MVR mode name differs from the catalog. For example,
`DMX Mode` does not prevent downloading ELP PAR with `Basic` and `Compact` modes.
The DMX mode is assigned automatically after download, without a picker or
compatibility confirmation. Priority is: the MVR mode name (ignoring case,
spaces and punctuation), a unique mode with the original profile's channel count,
then a unique mode inferred from repeated equal patch spacing when that count is
unknown. Details show which evidence was used. Selecting another catalog candidate
or using full-catalog search follows the same automatic mode assignment; missing
catalog modes are resolved from the downloaded package.

**Preferences → GDTF → Preselect and apply best matches requiring review**
is enabled by default. A **Review required** row shows the suggested profile
and mode, with the revision ID in details. For example, an imported `Mode 2`
can suggest `Mode2: Full 1Group 16bit`. Review the selection or choose another
source. **OK** downloads missing revisions and checks the actual package before
applying it. These suggestions never close the queue automatically or create
confirmed dictionary mappings. Disable the option to keep the previous fallback
selection. Strict matching and the inference setting still apply.

When reviewing matches, the queue can ignore packaging labels such as `Boxed`
if the manufacturer and model agree. It may propose a mode with one extra
channel when the patch supports it. Repeated spacing is measured separately
in each universe. A single gap can support a profile with just one mode.
Check the suggestion before pressing **OK**. DMX addresses stay unchanged.

When a console appends the DMX mode to a family name, the queue can suggest an optical variant matching the manufacturer, mode and channel count. For a numeric mode such as `8` with eight channels, it prefers a native mode over a named emulation. Check the channel functions before accepting. With review preselection enabled, equally supported models or modes get a stable selection and a review warning. Confirm or change the selection before accepting.

Selecting a catalog revision loads its actual GDTF. The mode controls stay disabled during download and validation. Choose a mode from the file or switch sources before pressing **OK**. The queue reuses downloads and removes unused copies when closed. A trailing lens annotation can yield a review suggestion when the manufacturer, base model, mode and channel count match.

When a console lists two alternative models and a numbered mode, the queue can
propose a matching catalog model for review. Check the mode before pressing OK.
The space between patched addresses is a hint. Insufficient space or overlapping
addresses do not prevent profile assignment or move fixtures to other addresses.
Check the patch for conflicts after importing.

If no mode can be proposed, the file stays downloaded and the original MVR
profile and modes remain selected. The row explains this fallback; **OK** can
continue without choosing a mode. **Choose DMX mode...** remains an optional manual
override. Several imported modes are preserved rather than collapsed into one.

Each row has mutually exclusive **MVR**, **Perastage** and **Selected file**
checkboxes. Unavailable sources are disabled. MVR preserves the imported instance
modes; Perastage selects an available library profile; Selected file restores the
last downloaded or local choice. Switching back to a downloaded file reuses its
validated package. **Downloaded; identical to original MVR** means the downloaded
bytes were compared with the embedded profile and matched exactly; a shared name
or FixtureTypeID does not establish file equality.

Use **Search GDTF Share...** to select a revision from the full existing catalog
browser, or **Load local GDTF...** to validate and copy a local profile into the
import's resources. Compatible local profiles also receive a mode automatically
when the imported evidence identifies one. Otherwise, a manual mode choice is
available. Review any model, mode or footprint differences. The original local file remains unchanged. Available fallback
sources can be selected explicitly from the same row.

The option **Close GDTF download window automatically when finished** is available
only in **Preferences → MVR Import/Export** and defaults to off. With automatic
close enabled, safe completed choices continue the import directly. Ambiguous or
failed results remain open for review.

Original GDTF Share filenames are decoded once from the HTTP response, including
encoded `@` separators. Local filenames retain their literal characters.

The queue shows catalog/sign-in activity, elapsed time, analysis progress by
fixture type and download bytes. Green indicates a successful download, reuse or
local selection; amber indicates an original MVR or application fallback; red
indicates a failure or unresolved profile.

Candidates list all available modes and their channel counts. Missing catalog
metadata is shown as unavailable, rather than zero channels, and is updated from
the actual package after downloading. The imported mode and its known channel
count appear in the details. Patch inference requires at least two equal adjacent intervals in the same
universe, with no duplicate or invalid addresses or intervening fixtures of
another type. It never overrides a known original channel count or breaks a tie
between modes with the same footprint. Gaps may include unused addresses, and
equal footprints do not guarantee equal DMX channel functions.

**Cancel**, **Escape** and the window close button stop the queue and continue
importing with the original MVR profiles and modes for all its rows. This discards
all queue substitutions, including completed downloads and local selections.
Use **OK** to accept the results.

**OK** also retries failed downloads. To continue with an original profile after
a failure, select its **MVR** source and press **OK**. Canceling authentication
stops the remaining attempts without repeating the sign-in dialog for every row.

Accepted downloaded, local-file and application-library replacements are retained
with the scene. Saving a project embeds the selected profiles and modes in its
`scene.mvr`; reopening and subsequent MVR export do not need GDTF Share or the
original download directory. Moving the saved project keeps those resources with it.
If an assigned GDTF becomes unavailable or invalid, saving/exporting reports an
error and retains the previous saved file. Restore that selected resource or
explicitly choose another profile; Perastage does not silently replace it with a
dummy or the original imported definition.

Balanced matching can infer a compatible DMX mode. Orange rows distinguish inferred modes from choices requiring review. Disable inference or request a fresh catalog in GDTF preferences. For strict MVR readers, save a PSTG first and choose **Omit extended UserData** during standalone export. This excludes populated provider blocks, including third-party data, from that copy.

## Replace profiles in the current scene

Select editable fixtures in the Fixtures table or either viewer. Right-click a selected fixture and choose **Find replacement in GDTF Share...**. The manual **Replace fixtures...** command is still available. Different source profiles or modes get separate rows, even when the displayed model is identical.

**Downloaded** counts packages. **Ready** counts choices validated for the queue. Choose **Keep current** to skip one group, including a group without a profile. Check proposed modes before pressing **OK**. This command always waits for confirmation. **Cancel** leaves the bindings unchanged. An incompatible break, universe boundary or network connection keeps that instance on its current profile. Expand the result details to see affected UUIDs. One **Undo** restores the whole batch.
