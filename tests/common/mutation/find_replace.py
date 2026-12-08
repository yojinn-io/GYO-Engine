"""The text edit of one mutant: replace the one exact occurrence of "find" in a file's bytes.

Catalogs write "find" and "replace" with LF line breaks, as the files are in the repository. A checkout with
core.autocrlf (Windows) turns a file into CRLF only when its blob has no CR at all, and then every LF becomes CRLF
(git's convert.c, will_convert_lf_to_crlf and crlf_to_worktree). So a file with CRLF and no lone LF is matched with
the line breaks of find and replace turned into CRLF, the inverse of that conversion: each occurrence there is one
occurrence in the blob. Any other file (LF, mixed, lone CR) is what the blob holds and is matched as written.
Only the replaced bytes change; the rest of the file keeps its line breaks.
"""


def uses_crlf(data):
    """True when data has a CRLF and no LF without a CR before it."""
    crlf = data.count(b"\r\n")
    return crlf > 0 and crlf == data.count(b"\n")


def apply(original, find, replace):
    """(occurrences of find in original, original with every occurrence replaced), on UTF-8 bytes."""
    if uses_crlf(original):
        find, replace = find.replace("\n", "\r\n"), replace.replace("\n", "\r\n")
    find_bytes, replace_bytes = find.encode("utf-8"), replace.encode("utf-8")
    return original.count(find_bytes), original.replace(find_bytes, replace_bytes)
