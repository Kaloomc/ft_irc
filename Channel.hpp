#ifndef CHANNEL_HPP
#define CHANNEL_HPP
# include <string>
# include <map>
# include "CommandHandler.hpp"
# include <set>
# include <cstddef>

class Channel
{
    private:
		std::string _name;
		std::map<int, bool> _members;
		std::set<int> _invited;
		bool _inviteOnly;
		std::string _topic;
		bool _topicSet;
		bool _topicRestricted;
		std::string _key;
		bool _hasKey;
		size_t _userLimit;
		bool _hasUserLimit;

    public:
        Channel();
		Channel(const std::string &name);
        Channel(const Channel& other);
        Channel& operator=(const Channel& other);
        ~Channel();

		const std::string getName() const;
		bool hasMember(int fd) const;
		bool isOperator(int fd) const;
		void addMember(int fd);
		void removeMember(int fd);
		void addOperator(int fd);
		void removeOperator(int fd);
		const std::map<int, bool> &getMembers() const;
		void addInvitation(int fd);
		void removeInvitation(int fd);
		bool isInvited(int fd) const;
		bool isInviteOnly() const;
		void setInviteOnly(bool enabled);
		const std::string &getTopic() const;
		bool hasTopic() const;
		void setTopic(const std::string &topic);
		void clearTopic();
		bool isTopicRestricted() const;
		void setTopicRestricted(bool enabled);
		bool hasKey() const;
		const std::string &getKey() const;
		void setKey(const std::string &key);
		void removeKey();
		bool hasUserLimit() const;
		size_t getUserLimit() const;
		void setUserLimit(size_t limit);
		void removeUserLimit();
};

#endif
