# Lexer upgrade check for BowPad #432 / ScintillaOrg/lexilla#400.
# The entire bracket comment should be styled as a comment, including the
# apparent CMake command and the shorter delimiter inside it.
#[=[
message(FATAL_ERROR "inside a comment")
]]
]=]

# The content below should be styled as a literal string, including the #.
set(example [==[
# inside a string
]=]
]==])

# Normal command highlighting should resume here.
message(STATUS "done")
