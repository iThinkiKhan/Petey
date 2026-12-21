#pragma once
namespace petey {
struct Project {const char *name,*tag,*description,*question;};
inline constexpr Project projects[]={
    {"Gladiator","ROBOTICS / SYSTEMS","A conversation about building robots: power, control, feedback and the practical work of making hardware cooperate.","Ask Jim about Gladiator."},
    {"Nightrider","LIGHT / MOTION / IDEAS","Explore one of Jim's projects and the experiments behind it. A place for the next live demonstration.","Ask Jim to show you Nightrider."},
    {"Frank -> Petey","A DESK ROBOT GOES PLACES","Frank's voice and personality meet a touch desk display. Petey brings that companion onto one battery-ready board.","You're holding the next chapter."},
    {"Connected things","NETWORKING / COMMUNITY","A mobile network brings booth devices together. Look at the real Wi-Fi and BLE signals around this badge.","Tap Signal to see what's nearby."},
    {"Make it work","IT COMPANY","Practical IT meets curiosity: troubleshooting, networking, electronics and experiments that turn into useful tools.","What are you working on?"}
};
inline constexpr unsigned projectCount=sizeof(projects)/sizeof(*projects);
}
