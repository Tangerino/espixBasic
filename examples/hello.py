"""The smallest host: run a program and show what it prints.

Runs wherever mpBASIC does, the MicroPython unix port included.
"""

import mpbasic

PROGRAM = """
REM Squares
FOR I = 1 TO 5
    PRINT I, " squared is ", I ^ 2, "\\n"
NEXT
PRINT "Today is ", $DATE, "\\n"
"""

mpbasic.run_sync(mpbasic.Basic(PROGRAM))
