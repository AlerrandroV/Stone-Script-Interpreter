# Fails unless FILE contains EXPECT: cmake -DFILE= -DEXPECT= -P expect.cmake
file(READ "${FILE}" text)
string(FIND "${text}" "${EXPECT}" at)
if(at EQUAL -1)
  message(FATAL_ERROR "${FILE} does not contain ${EXPECT}")
endif()
