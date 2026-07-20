# Operations and evidence handling

## Safe invocation

Run the tool against a mounted, read-only evidence copy whenever possible. Keep report output on a separate volume or a sibling path outside the selected root. Record the tool version, command line, operating system, and report hashes in the case notes.

The program only reads source files, but operating-system access time policies are outside its control. A forensic workflow should therefore use a write blocker or read-only mount where acquisition integrity matters.

## Warnings are evidence

Do not discard `warnings.csv`. It identifies paths that could not be enumerated, read, or hashed and files that changed during processing. A scan with warnings is not a complete inventory.

## Scale model

The traversal queue is bounded to avoid unbounded path accumulation. File reports stream directly to disk. Duplicate detection writes hash rows into 64 temporary shards below the report directory and resolves one shard at a time. The shard directory is removed after a successful run; an interrupted run may leave it behind and it can be deleted only from the selected report output.

## Platform behavior

Linux builds use OpenSSL for hashing and a small C POSIX adapter for owner, permissions, and inode metadata-change time. POSIX does not guarantee a portable creation timestamp, so the report uses `metadata_changed` rather than mislabeling `ctime` as creation time. Windows builds use BCrypt and portable filesystem metadata; owner is intentionally blank until a Windows ACL adapter is added.
