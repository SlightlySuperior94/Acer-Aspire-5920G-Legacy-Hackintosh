"""make_public.py and make_repos.py import a file private_words.py. This is what one looks like.
The real one holds names, folders and serial numbers that must not become public, so it stays at home.
Each pair is a regular expression (bytes) and what goes in its place. Keep the replacement as long as the original
where the text sits inside a program."""
NAMES = [(rb"\bJane's\b", b"the owner's"), (rb'\bJane\b', b'the owner'), (rb'C02XXXXXXXXX', b'W00000000001')]   # everywhere
SOURCE = NAMES + [(rb'/Users/jane/work', b'/opt/build')]                                                        # only in the sources
ROM_OLD = bytes.fromhex('0123456789ab')                                                                         # the old ROM value in the set-ups
