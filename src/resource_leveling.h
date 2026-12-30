#ifndef RESOURCE_LEVELING_H
#define RESOURCE_LEVELING_H

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <numeric>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <set>
#include <tuple>
#include <iomanip>


enum class Order { Ascending, Descending };

struct Assignment {
    int machine_id;
    int start_time;
};

struct Interval {
    int ES;
    int LS;
};

struct Job {
    int id;
    int duration;
    int resource;
    std::vector<int> pred;
    std::vector<int> succ;

    Job(int id, int duration, int resource);
    Job(int id, int duration, int resource,
        const std::vector<int>& pred, const std::vector<int>& succ);
};

template <typename Key>
std::vector<int> sort_by_key(const std::vector<Job>& jobs, Key key, Order order);

void add_event(std::map<int, int>& events, int time, int resource);
int get_event_delta(const std::map<int, int>& events, int time);
std::map<int, int> get_events_from_assignment(
    const std::vector<Job>& jobs,
    const std::vector<Assignment>& assignments);

class SchedulingProblem {
    int machines;
    std::vector<Job> jobs;
    std::function<double(int)> costfunc;
    bool with_precedences;
    bool with_one_durations;

public:
    SchedulingProblem(int machines,
                      const std::vector<int>& durations,
                      const std::vector<int>& resources,
                      std::function<double(int)> costfunc);

    SchedulingProblem(int machines,
                      const std::vector<int>& durations,
                      const std::vector<int>& resources,
                      std::function<double(int)> costfunc,
                      const std::vector<std::vector<int>>& pred,
                      const std::vector<std::vector<int>>& succ);

    void print();
    std::vector<Assignment> list_schedule();
    std::vector<Assignment> pred_list_schedule();
    std::vector<Assignment> simple_solve();
    std::vector<Assignment> solve();
    bool is_predecessor(int job1, int job2);

    friend struct Schedule;
    friend struct Instance;
};

struct Schedule {
    Schedule(const SchedulingProblem& problem,
             const std::vector<Assignment>& assignments);

    SchedulingProblem problem;
    std::map<int, int> events;
    std::vector<Assignment> assignments;
    std::vector<std::list<int>> jobs_on_machines;
    int T;
    std::vector<int> machine_space;

    int duration(int jobid);
    int resource(int jobid);
    int completion_time(int jobid);
    int start_time(int jobid);
    const std::vector<int>& pred(int jobid) const;
    const std::vector<int>& succ(int jobid) const;

    double evaluate_schedule(std::function<double(int)> costfunc,
                             int from, int to);
    int get_starting_load(int start_time);

    double remove_job(int jobid, std::function<double(int)> costfunc,
                      bool cost_change, bool temp);
    double add_job(int jobid, int start_time, int machine_id,
                   std::function<double(int)> costfunc,
                   bool temp, bool cost_change);

    std::vector<Interval> compute_possible_start_times(int machine_id);
    bool best_start_times_on_machine(int machine_id);
    std::vector<double> get_job_scores(std::string method,bool normalized);
    std::vector<double> get_machine_scores(std::string method);
    void best_start_times();

    bool swap_heuristic(std::string method,
                        bool normalized,
                        int& successful_swaps,
                        int& unsuccessful_swaps,
                        int possible_swaps,
                        double bound_for_unsuccessful_swaps_job_rate);

    bool rescheduling_heuristics(std::string method,
                                 bool normalized,
                                 int max_jobs_to_try,
                                 int& n_successful_reschedules,
                                 int& n_unsuccessful_reschedules);

    void print(std::function<double(int)> costfunc);
};

struct Instance {
    SchedulingProblem problem;
    Schedule solution;

    double initial_cost = 0.0;
    double final_cost = 0.0;
    double LB_cost = 0.0;
    double improve_percentage = 0.0;
    double cost_from_LB_percentage = 0.0;
    int range = 0;
    double level_score = 0.0;

    int makespan = 0;
    int LB_makespan = 0;

    double runtime = 0.0;
    int n_successful_swaps = 0;
    int n_unsuccessful_swaps = 0;
    int n_successful_swaps_cwr = 0;
    int n_unsuccessful_swaps_cwr = 0;
    int n_successful_swaps_arr = 0;
    int n_unsuccessful_swaps_arr = 0;
    int n_successful_reschedule_candidates = 0;
    int n_unsuccessful_reschedule_candidates = 0;
    double best_start_times_runtime = 0.0;
    double avg_swap_runtime = 0.0;
    double avg_reschedule_runtime = 0.0;
    int iterations = 0;

    std::vector<double> cost_per_iteration;

    bool best_start_times_at_start = false;
    int possible_swaps = 0;
    double bound_for_unsuccessful_swaps_job_rate = 0.0;
    int bound_for_possible_reschedules = 0;
    int bound_for_unsuccessful_reschedules = 0;
    int max_iterations_with_failed_reschedules = 0;
    std::string heuristic_order = "CAR";
    int max_iterations = 100;

    Instance(SchedulingProblem problem,
             bool best_start_times_at_start,
             int possible_swaps,
             double bound_for_unsuccessful_swaps_job_rate,
             int bound_for_possible_reschedules,
             int bound_for_unsuccessful_reschedules,
             std::string heuristic_order,
             int max_iterations_with_failed_reschedules);

    void run();
    void print();
    void print_json() const;
    bool is_feasible() const;
};

#endif // RESOURCE_LEVELING_H
