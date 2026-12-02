NAME		= ircserv

CXX			= c++
CXXFLAGS	= -Wall -Wextra -Werror -std=c++98 -MMD -MP

OBJ_DIR		= obj

SRC			= main.cpp Server.cpp Client.cpp \
			  CommandHandler.cpp parsing.cpp Channel.cpp IrcUser.cpp

OBJ			= $(addprefix $(OBJ_DIR)/, $(SRC:.cpp=.o))
DEP			= $(OBJ:.o=.d)

# test partie A (faux CommandHandler)
STUB_NAME	= ircserv_stub
STUB_SRC	= main.cpp Server.cpp Client.cpp IrcUser.cpp tests/CommandHandlerStub.cpp
STUB_OBJ	= $(addprefix $(OBJ_DIR)/, $(STUB_SRC:.cpp=.o))
STUB_DEP	= $(STUB_OBJ:.o=.d)

all: $(NAME)

$(NAME): $(OBJ)
	$(CXX) $(CXXFLAGS) $(OBJ) -o $(NAME)

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I. -c $< -o $@

stub: $(STUB_NAME)

$(STUB_NAME): $(STUB_OBJ)
	$(CXX) $(CXXFLAGS) $(STUB_OBJ) -o $(STUB_NAME)

clean:
	rm -rf $(OBJ_DIR)

fclean: clean
	rm -f $(NAME) $(STUB_NAME)

re: fclean all

-include $(DEP) $(STUB_DEP)

.PHONY: all clean fclean re stub
