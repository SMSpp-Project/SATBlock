##############################################################################
################################ makefile ####################################
##############################################################################
#                                                                            #
#   makefile of satgen / satpart                                             #
#                                                                            #
#                              Antonio Frangioni                             #
#                          Dipartimento di Informatica                       #
#                              Universita' di Pisa                           #
#                                                                            #
##############################################################################

# module name
NAME = satgen satpart

# basic directory
DIR = .

# common flags
COMMON_SW = -std=c++20 $(SMSppSWERR)

# debug switches
SW_DEBUG = -g $(SMSppSWDBG) -fno-inline $(COMMON_SW)
# debug switches with address sanitizer and extra pedantic warning
SW_DEBUG_ASAN = -g3 $(SMSppSWDBG) -fno-inline $(COMMON_SW) \
	-fsanitize=undefined -fsanitize=address -fno-omit-frame-pointer \
	-Wpedantic -Wextra -Wno-unused-parameter -Wno-enum-compare
# production switches
SW_RELEASE = -O3 $(COMMON_SW) -DNDEBUG

# compiler
CC = clang++

# default target- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

BUILD_MODE = release

default: $(BUILD_MODE)

# debug target- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

debug: SW = $(SW_DEBUG)
debug: BUILD_MODE = debug
debug: $(NAME)

# debug_asan target- - - - - - - - - - - - - - - - - - - - - - - - - - - - -

debug_asan: SW = $(SW_DEBUG_ASAN)
debug_asan: BUILD_MODE = debug
debug_asan: $(NAME)

# release target- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

release: SW = $(SW_RELEASE)
release: BUILD_MODE = release
release: $(NAME)

# clean target- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

clean::
	rm -f $(DIR)/*.o $(DIR)/*~ $(NAME)

# define & include the necessary modules- - - - - - - - - - - - - - - - - - -
# if a module is not used in the current configuration, just comment out the
# corresponding include line
# each module outputs some macros to be used here:
# *OBJ is the final object(s) / library
# *LIB is the external libraries + -L< libdirs >
# *H   is the list of all include files
# *INC is the -I< include directories >

# SATBlock
SATBkSDR = ..
include $(SATBkSDR)/makefile-c

# main module (linking phase) - - - - - - - - - - - - - - - - - - - - - - - -

# object files
MOBJ =  $(SATBkOBJ)

# libraries
MLIB =  $(SATBkLIB)

$(NAME): %: $(MOBJ) $(DIR)/%.o
	$(CC) -o $@ $(DIR)/$@.o $(MOBJ) $(MLIB) $(SW)

# dependencies: every .o from its .cpp + every recursively included .h- - - -

# include directives
MINC =  $(SATBkINC)

# includes
MH =    $(SATBkH)

# compile command

$(DIR)/satgen.o: $(DIR)/satgen.cpp $(MH)
	$(CC) -c $*.cpp -o $@ $(MINC) $(SW)

$(DIR)/satpart.o: $(DIR)/satpart.cpp $(MH)
	$(CC) -c $*.cpp -o $@ $(MINC) $(SW)

# install/uninstall - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
# installed as smspp_satgen and smspp_satpart, as CMake does

# check if the user is in the sudoers file
ifeq ($(shell id -u),0)
    prefix = /opt/smspp-project
else
    prefix = $(HOME)/smspp-project
endif
bindir = $(prefix)/$(BUILD_MODE)/bin

install: $(NAME)
	for t in $(NAME); do \
	    install -s -D $$t $(DESTDIR)$(bindir)/smspp_$$t; done

uninstall:
	for t in $(NAME); do rm -f $(DESTDIR)$(bindir)/smspp_$$t; done

# distclean target- - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

distclean: clean

# phony targets - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

.PHONY: debug debug_asan release install uninstall clean distclean

############################ End of makefile #################################
