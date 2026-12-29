// View router for managing view switching
#ifndef VIEW_ROUTER_H
#define VIEW_ROUTER_H

#include "View.h"
#include <vector>

class ViewRouter {
private:
    std::vector<View*> views;
    int currentViewIndex;

public:
    ViewRouter() : currentViewIndex(-1) {}

    void registerView(View* view) {
        views.push_back(view);
        if (currentViewIndex == -1) {
            currentViewIndex = 0;
        }
    }

    void setCurrentView(int index) {
        if (index >= 0 && index < views.size()) {
            if (currentViewIndex >= 0 && currentViewIndex < views.size()) {
                views[currentViewIndex]->onDeactivate();
            }
            currentViewIndex = index;
            views[currentViewIndex]->onActivate();
        }
    }

    void setCurrentView(const char* name) {
        for (size_t i = 0; i < views.size(); i++) {
            if (strcmp(views[i]->getName(), name) == 0) {
                setCurrentView(i);
                return;
            }
        }
    }

    View* getCurrentView() {
        if (currentViewIndex >= 0 && currentViewIndex < views.size()) {
            return views[currentViewIndex];
        }
        return nullptr;
    }

    void nextView() {
        if (!views.empty()) {
            setCurrentView((currentViewIndex + 1) % views.size());
        }
    }

    void previousView() {
        if (!views.empty()) {
            int newIndex = currentViewIndex - 1;
            if (newIndex < 0) {
                newIndex = views.size() - 1;
            }
            setCurrentView(newIndex);
        }
    }

    int getViewCount() const {
        return views.size();
    }
};

#endif
