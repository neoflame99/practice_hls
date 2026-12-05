"""Read the project's memory annotation for Make."""
import re
import sys
from pathlib import Path

source = Path(sys.argv[1]).read_text()
source = re.sub(r"/\*.*?\*/|//[^\n]*", "", source, flags=re.S)
types = re.findall(r"^\s*#\s*pragma\s+hls_mem\s+([^\n]+)", source, re.M)
if len(types) != 1 or types[0].strip() not in ("singleport", "1R1W"):
    sys.exit("Expected one hls_mem singleport or hls_mem 1R1W pragma")
print(types[0].strip())
