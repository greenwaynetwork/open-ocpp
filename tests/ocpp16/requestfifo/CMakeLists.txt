######################################################
#   Unit tests for Charge Point Request FIFO classes  #
######################################################


# Unit tests for the retransmission of the transaction related requests
add_executable(test_requestfifo test_requestfifo.cpp)
target_link_libraries(test_requestfifo ${OPENOCPP_COMMON_TEST_LIBS})
add_test(
  NAME test_requestfifo
  COMMAND test_requestfifo
)
