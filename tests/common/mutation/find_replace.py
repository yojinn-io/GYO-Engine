"""The text edit of one mutant: replace the one exact occurrence of "find" in a file's bytes.

Catalogs write "find" and "replace" with LF line breaks, as the files are in the repository. A checkout with
core.autocrlf (Windows) turns a file into CRLF only when its blob has no CR at all, and then every LF becomes CRLF
(git's convert.c, will_convert_lf_to_crlf and crlf_to_worktree). So a file with CRLF and no lone LF is matched with
the line breaks of find and replace turned into CRLF, the inverse of that conversion: each occurrence there is one
occurrence in the blob. Any other file (LF, mixed, lone CR) is what the blob holds and is matched as written.
Only the replaced bytes change; the rest of the file keeps its line breaks.
"""


class Stale(Exception):
    """find is not in the file exactly once."""

    def __init__(self, count):
        super().__init__(f"text found {count} times")
        self.count = count


def uses_crlf(data):
    """True when data has a CRLF and no LF without a CR before it."""
    crlf = data.count(b"\r\n")
    return crlf > 0 and crlf == data.count(b"\n")


def as_crlf(text):
    return text.replace("\r\n", "\n").replace("\n", "\r\n")


def mutate(original, find, replace):
    """original with its one occurrence of find replaced, on UTF-8 bytes; Stale when find is not there once."""
    if uses_crlf(original):
        find, replace = as_crlf(find), as_crlf(replace)
    find_bytes = find.encode("utf-8")
    count = original.count(find_bytes)
    if count != 1:
        raise Stale(count)
    return original.replace(find_bytes, replace.encode("utf-8"))
