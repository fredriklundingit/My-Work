#pragma once
#include <tge/components/Component.h>
#include <memory>
#include <vector>

class UIRelationship_C : public Component
{
public:
    void SetParent(std::shared_ptr<GameObject> aParent) { myParent = aParent; }
    GameObject* GetParent() const { return myParent.get(); }
    void AddChild(std::shared_ptr<GameObject> aChild) { myChildren.push_back(aChild); }
    const std::vector<std::shared_ptr<GameObject>>& GetChildren() const { return myChildren; }
private:
    std::shared_ptr<GameObject> myParent;  // if this parent has a parent
    std::vector<std::shared_ptr<GameObject>> myChildren;
};