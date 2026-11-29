#!/bin/sh

### Constants
c_valgrind_min=1
test_output="${s_basename}-stdout.txt"
test_stderr="${s_basename}-stderr.txt"

### Actual command
scenario_cmd() {
	cd "${scriptdir}/http" || exit

	setup_check "test_http"
	${c_valgrind_cmd}			\
	    ./test_http 1> "${test_output}"	\
	    2> "${test_stderr}"
	echo "$?" > "${c_exitfile}"
}
