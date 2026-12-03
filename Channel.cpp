#include "Channel.hpp"

Channel::Channel() : _name(), _inviteOnly(false), _topicSet(false), _topicRestricted(false), _hasKey(false), _userLimit(0), _hasUserLimit(false)
{
}

Channel::Channel(const std::string &name) : _name(name), _inviteOnly(false), _topicSet(false), _topicRestricted(false), _hasKey(false), _userLimit(0), _hasUserLimit(false)
{
}

Channel::Channel(const Channel& other)
{
    *this = other;
}

Channel& Channel::operator=(const Channel& other)
{
    if (this != &other)
    {
        _name = other._name;
        _members = other._members;
        _invited = other._invited;
        _inviteOnly = other._inviteOnly;
        _topic = other._topic;
        _topicSet = other._topicSet;
        _topicRestricted = other._topicRestricted;
        _key = other._key;
        _hasKey = other._hasKey;
        _userLimit = other._userLimit;
        _hasUserLimit = other._hasUserLimit;
    }
    return *this;
}

Channel::~Channel()
{
}


const std::string Channel::getName() const
{
	return (_name);
}

const std::map<int, bool> &Channel::getMembers() const
{
	return (_members);
}

bool Channel::hasMember(int fd) const
{
	return(_members.find(fd) != _members.end());
}

bool Channel::isOperator(int fd) const
{
	std::map<int, bool>::const_iterator it = _members.find(fd);
	if (it == _members.end())
		return (false);
	return (it->second);
}

void Channel::addMember(int fd)
{
	std::map<int, bool>::const_iterator it = _members.find(fd);
	if (it == _members.end())
	{
		_members[fd] = false;
	}
}

void Channel::removeMember(int fd)
{
	_members.erase(fd);
	_invited.erase(fd);
}

void Channel::addOperator(int fd)
{
	std::map<int, bool>::iterator it = _members.find(fd);
	if(it != _members.end())
		it->second = true;
}

void Channel::removeOperator(int fd)
{
	std::map<int, bool>::iterator it = _members.find(fd);
	if (it != _members.end())
		it->second = false;
}

void Channel::addInvitation(int fd)
{
    _invited.insert(fd);
}

void Channel::removeInvitation(int fd)
{
    _invited.erase(fd);
}

bool Channel::isInvited(int fd) const
{
    return _invited.find(fd) != _invited.end();
}

bool Channel::isInviteOnly() const
{
    return _inviteOnly;
}

void Channel::setInviteOnly(bool enabled)
{
    _inviteOnly = enabled;
}

const std::string &Channel::getTopic() const
{
    return _topic;
}

bool Channel::hasTopic() const
{
    return _topicSet;
}

void Channel::setTopic(const std::string &topic)
{
    _topic = topic;
    _topicSet = true;
}

void Channel::clearTopic()
{
    _topic.clear();
    _topicSet = false;
}

bool Channel::isTopicRestricted() const
{
    return _topicRestricted;
}

void Channel::setTopicRestricted(bool enabled)
{
    _topicRestricted = enabled;
}
bool Channel::hasKey() const
{
    return _hasKey;
}

const std::string &Channel::getKey() const
{
    return _key;
}

void Channel::setKey(const std::string &key)
{
    _key = key;
    _hasKey = true;
}

void Channel::removeKey()
{
    _key.clear();
    _hasKey = false;
}

bool Channel::hasUserLimit() const
{
    return _hasUserLimit;
}

size_t Channel::getUserLimit() const
{
    return _userLimit;
}

void Channel::setUserLimit(size_t limit)
{
    _userLimit = limit;
    _hasUserLimit = true;
}

void Channel::removeUserLimit()
{
    _userLimit = 0;
    _hasUserLimit = false;
}
