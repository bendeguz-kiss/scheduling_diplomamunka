#include "resource_leveling.h"

// Egyszerű job konstruktor

Job::Job(int id, int duration, int resource)
    : id(id), duration(duration), resource(resource) {}

Job::Job(int id, int duration, int resource, const std::vector<int> &pred,
         const std::vector<int> &succ)
    : id(id), duration(duration), resource(resource), pred(pred), succ(succ) {}

// Egyszerű ütemezési probléma konstruktor

SchedulingProblem::SchedulingProblem(int machines,
                                     const std::vector<int> &durations,
                                     const std::vector<int> &resources,
                                     std::function<double(int)> costfunc)
    : machines(machines), costfunc(costfunc) {
  int n = durations.size();
  bool all_ones = true;
  for (int i = 0; i < n; ++i) {
    if (durations[i] != 1) {
      all_ones = false;
    }
    jobs.push_back(Job(i, durations[i], resources[i]));
  }
  with_precedences = false;
  with_one_durations = all_ones;
}

SchedulingProblem::SchedulingProblem(int machines,
                                     const std::vector<int> &durations,
                                     const std::vector<int> &resources,
                                     std::function<double(int)> costfunc,
                                     const std::vector<std::vector<int>> &pred,
                                     const std::vector<std::vector<int>> &succ)
    : machines(machines), costfunc(costfunc) {
  int n = durations.size();

  bool any_precedences = false;
  bool all_ones = true;
  for (int i = 0; i < n; ++i) {
    if (durations[i] != 1) {
      all_ones = false;
    }
    if (!pred[i].empty() || !succ[i].empty()) {
      any_precedences = true;
    }
    jobs.push_back(Job(i, durations[i], resources[i], pred[i], succ[i]));
  }
  with_precedences = any_precedences;
  with_one_durations = all_ones;
}

// Egyszerű kiíró metódus
void SchedulingProblem::print() {
  std::cout << "Problem:\n";
  std::cout << "Machines: " << machines << "\n";
  int n = jobs.size();
  for (int j = 0; j < n; ++j) {
    std::cout << "Job " << j << ", Duration: " << jobs[j].duration
              << ", Resource " << jobs[j].resource << "\n";
  }
}

// Jobok rendezése kulcs alapján
template <typename Key>
std::vector<int> sort_by_key(const std::vector<Job> &jobs, Key key,
                             Order order) {
  int n = jobs.size();

  std::vector<int> idx(n);
  std::iota(idx.begin(), idx.end(), 0);

  if (order == Order::Ascending) {
    std::sort(idx.begin(), idx.end(),
              [&](int i, int j) { return key(jobs[i]) < key(jobs[j]); });
  } else if (order == Order::Descending) {
    std::sort(idx.begin(), idx.end(),
              [&](int i, int j) { return key(jobs[i]) > key(jobs[j]); });
  }

  return idx;
}

bool SchedulingProblem::is_predecessor(int job_1, int job_2) {
  const auto &predecessors = jobs[job_2].pred;

  return std::find(predecessors.begin(), predecessors.end(), job_1) !=
         predecessors.end();
}

// Eventek hozzáadása. A 0 eventeket töröljük
void add_event(std::map<int, int> &events, int time, int resource) {
  events[time] += resource;

  if (events[time] == 0) {
    events.erase(time);
  }
}

// Egy adott időpontbeli event megtalálása
int get_event_delta(const std::map<int, int> &events, int time) {
  auto it = events.find(time);
  if (it != events.end()) {
    return it->second;
  }
  return 0;
}

// Eventek kigyűjtése, jobok elejét és végét nézve
std::map<int, int>
get_events_from_assignment(const std::vector<Job> &jobs,
                           const std::vector<Assignment> &assignments) {

  std::map<int, int> events;

  int n = assignments.size();

  for (int j = 0; j < n; ++j) {
    int start = assignments[j].start_time;
    int end = start + jobs[j].duration;

    add_event(events, start, jobs[j].resource);
    add_event(events, end, -jobs[j].resource);
  }
  return events;
}

// Ha 2 gép van és egy hosszú jobok, akkor meg lehet oldani egyszerűen
std::vector<Assignment> SchedulingProblem::simple_solve() {

  int n = jobs.size();
  std::vector<Assignment> sol(n);
  std::vector<int> order = sort_by_key(
      jobs, [](const Job &j) { return j.resource; }, Order::Descending);
  int T = (n + 1) / 2;

  for (int k = 0; k < T; ++k) {
    int j1 = order[k];
    int j2 = -1;
    if (n % 2 == 1) {
      if (k > 0) {
        j2 = order[n - k];
      }
    } else {
      j2 = order[n - k - 1];
    }
    if (j2 == -1) {
      sol[j1] = {0, k};
    } else {
      sol[j1] = {0, k};
      sol[j2] = {1, k};
    }
  }

  return sol;
}

// Egyszerű lstás ütemezés, a jobokat feldolgozási idő szerint nem növekvő
// sorrendben feldolgozva
std::vector<Assignment> SchedulingProblem::list_schedule() {

  int n = jobs.size();

  std::vector<Assignment> sol(n);

  std::vector<int> machine_available(machines, 0);
  std::vector<int> order = sort_by_key(
      jobs, [](const Job &j) { return j.duration; }, Order::Descending);

  for (int k = 0; k < n; ++k) {
    int j = order[k];
    int best_machine = 0;
    int best_start = machine_available[0];

    for (int m = 1; m < machines; ++m) {

      if (machine_available[m] < best_start) {
        best_machine = m;
        best_start = machine_available[m];
      }
    }

    sol[j] = {best_machine, best_start};
    machine_available[best_machine] += jobs[j].duration;
    int end = best_start + jobs[j].duration;
  }

  return sol;
}

std::vector<Assignment> SchedulingProblem::pred_list_schedule() {

  int n = jobs.size();

  std::vector<Assignment> sol(n);
  std::vector<int> remaining_preds(n);
  int t = 0;
  int scheduled_jobs = 0;
  std::set<int> free_machines;
  using RunningJob = std::tuple<int, int, int>;

  auto cmp = [&](int a, int b) { return jobs[a].duration < jobs[b].duration; };

  std::priority_queue<int, std::vector<int>, decltype(cmp)> available_jobs(cmp);
  std::priority_queue<RunningJob, std::vector<RunningJob>,
                      std::greater<RunningJob>>
      running_jobs;

  for (int m = 0; m < machines; ++m) {
    free_machines.insert(m);
  }

  for (int i = 0; i < n; ++i) {
    remaining_preds[i] = jobs[i].pred.size();
    if (remaining_preds[i] == 0) {
      available_jobs.push(i);
    }
  }
  while (scheduled_jobs < n) {
    while (!available_jobs.empty() && !free_machines.empty()) {
      int current_job = available_jobs.top();
      available_jobs.pop();

      int current_machine = *free_machines.begin();
      free_machines.erase(free_machines.begin());

      sol[current_job] = {current_machine, t};

      running_jobs.emplace(t + jobs[current_job].duration, current_job,
                           current_machine);

      ++scheduled_jobs;
    }
    if (scheduled_jobs == n) {
      break;
    }

    t = std::get<0>(running_jobs.top());

    while (!running_jobs.empty() && std::get<0>(running_jobs.top()) == t) {
      auto [finish, job, machine] = running_jobs.top();
      running_jobs.pop();

      free_machines.insert(machine);

      for (int succ : jobs[job].succ) {
        --remaining_preds[succ];
        if (remaining_preds[succ] == 0) {
          available_jobs.push(succ);
        }
      }
    }
  }
  return sol;
}

// Az általános megoldó algoritmus
std::vector<Assignment> SchedulingProblem::solve() {
  int n = jobs.size();

  if ((with_one_durations && machines == 2) && !with_precedences) {
    std::cerr << "The solution is optimal" << '\n';
    return SchedulingProblem::simple_solve();
  } else {
    if (with_precedences) {
      return SchedulingProblem::pred_list_schedule();
    } else {
      return SchedulingProblem::list_schedule();
    }
  }
}

// Segédfüggvények
int Schedule::duration(int jobid) { return problem.jobs[jobid].duration; };
int Schedule::resource(int jobid) { return problem.jobs[jobid].resource; };

int Schedule::completion_time(int jobid) {
  return assignments[jobid].start_time + duration(jobid);
};

int Schedule::start_time(int jobid) { return assignments[jobid].start_time; };
const std::vector<int> &Schedule::pred(int jobid) const {
  return problem.jobs[jobid].pred;
}
const std::vector<int> &Schedule::succ(int jobid) const {
  return problem.jobs[jobid].succ;
}

// Schedule konstruktor: T meghatározása az utolsó job befejezési ideje alapján,
// a jobok időrendben elmentése minden gépre jobs_on_machines vektorba
Schedule::Schedule(const SchedulingProblem &problem,
                   const std::vector<Assignment> &assignments)
    : problem(problem), assignments(assignments) {

  int n = assignments.size();
  events = get_events_from_assignment(problem.jobs, assignments);
  T = 0;
  for (int i = 0; i < n; ++i) {
    T = std::max(T, completion_time(i));
  }
  std::vector<std::list<int>> jobs_on_machines(problem.machines);
  std::vector<int> machine_space(problem.machines, T);
  for (int i = 0; i < n; ++i) {
    int m = assignments[i].machine_id;
    jobs_on_machines[m].push_back(i);
    machine_space[m] -= duration(i);
  }

  for (auto &machine_jobs : jobs_on_machines) {
    machine_jobs.sort([&](int a, int b) {
      return assignments[a].start_time < assignments[b].start_time;
    });
  }
  this->jobs_on_machines = jobs_on_machines;
  this->machine_space = machine_space;
}

// Schedule kiértékelés egy intervallumon, az eventek segítségével
double Schedule::evaluate_schedule(std::function<double(int)> costfunc,
                                   int from, int to) {
  int current_load = get_starting_load(from);
  int current_time = from;
  double cost = 0;

  auto it = events.upper_bound(from);

  for (; it != events.end() && it->first < to; ++it) {
    int time = it->first;
    int delta = it->second;

    cost += (time - current_time) * costfunc(current_load);

    current_load += delta;
    current_time = time;
  }
  cost += (to - current_time) * costfunc(current_load);

  return cost;
}

// Load lekérdezése adott időpontban
int Schedule::get_starting_load(int start_time) {
  int load = 0;
  for (auto [time, delta] : events) {
    if (time <= start_time) {
      load += delta;
    } else {
      break;
    }
  }
  return load;
}

// Job kivétele, event módosítás, ha kell költséget is számolunk
double Schedule::remove_job(int jobid, std::function<double(int)> costfunc,
                            bool cost_change, bool temp) {
  int start_time = assignments[jobid].start_time;
  int machine_id = assignments[jobid].machine_id;
  int job_duration = duration(jobid);
  int job_resource = resource(jobid);
  int end = start_time + job_duration;
  double cost = 0;
  if (cost_change == true) {

    double previous_cost = evaluate_schedule(costfunc, start_time, end);
    add_event(events, start_time, -job_resource);
    add_event(events, end, job_resource);
    double new_cost = evaluate_schedule(costfunc, start_time, end);
    cost = new_cost - previous_cost;
  } else {
    add_event(events, start_time, -job_resource);
    add_event(events, end, job_resource);
  }

  if (temp == true) {
    add_event(events, start_time, +job_resource);
    add_event(events, end, -job_resource);
  } else {
    machine_space[machine_id] += job_duration;
  }
  return cost;
}

// Job hozzáadása, event módosítás, ha kell költséget is számolunk, ha kell csak
// idősazkosan adjuk hozzá
double Schedule::add_job(int jobid, int start_time, int machine_id,
                         std::function<double(int)> costfunc, bool temp,
                         bool cost_change) {
  if (start_time < 0) {
    std::cerr << "NEGATIVE START IN ADD_JOB!\n"
              << "Job: " << jobid << '\n'
              << "Machine: " << machine_id << '\n'
              << "Start: " << start_time << '\n';

    throw std::runtime_error("Negative start time");
  }
  int job_duration = duration(jobid);
  int job_resource = resource(jobid);
  int end = start_time + job_duration;
  double cost = 0;
  if (cost_change == true) {

    double previous_cost = evaluate_schedule(costfunc, start_time, end);
    add_event(events, start_time, job_resource);
    add_event(events, end, -job_resource);
    double new_cost = evaluate_schedule(costfunc, start_time, end);
    cost = new_cost - previous_cost;
  } else {
    add_event(events, start_time, job_resource);
    add_event(events, end, -job_resource);
  }

  if (temp == true) {
    add_event(events, start_time, -job_resource);
    add_event(events, end, job_resource);
  } else {
    assignments[jobid].start_time = start_time;
    assignments[jobid].machine_id = machine_id;
    machine_space[machine_id] -= job_duration;
  }
  return cost;
}

std::vector<Interval> Schedule::compute_possible_start_times(int machine_id) {

  std::vector<int> machine_jobs(jobs_on_machines[machine_id].begin(),
                                jobs_on_machines[machine_id].end());
  int n = machine_jobs.size();
  std::vector<Interval> start_times(n);

  if (problem.with_precedences == false) {
    int ES = 0;
    int LS = T;

    for (int i = 0; i < n; ++i) {
      LS -= duration(machine_jobs[i]);
    }

    for (int i = 0; i < n; ++i) {
      start_times[i] = {ES, LS};
      ES += duration(machine_jobs[i]);
      LS += duration(machine_jobs[i]);
    }
  }

  else {
    int ES = 0;

    for (int i = 0; i < n; ++i) {
      for (int pred : pred(machine_jobs[i])) {
        int pred_machine = assignments[pred].machine_id;
        if (ES < completion_time(pred) && pred_machine != machine_id) {
          ES = completion_time(pred);
        }
      }
      start_times[i].ES = ES;
      ES += duration(machine_jobs[i]);
    }

    int LS = T;

    for (int i = n - 1; i >= 0; --i) {
      for (int succ : succ(machine_jobs[i])) {
        int succ_machine = assignments[succ].machine_id;
        if (LS > start_time(succ) && succ_machine != machine_id) {
          LS = start_time(succ);
        }
      }
      LS -= duration(machine_jobs[i]);
      start_times[i].LS = LS;
    }
  }
  return start_times;
}

// Legjobb kezdési idők
bool Schedule::best_start_times_on_machine(int machine_id) {
  std::list<int> job_list = jobs_on_machines[machine_id];

  int n = job_list.size();
  if (n == 0) {
    return true;
  }

  // Precedenciák nélkül egyszerűen ezek lesznek az ES_i és LS_i értékrk

  // Minden jobot leveszünk a gépről
  for (int jobid : job_list) {
    remove_job(jobid, problem.costfunc, false, false);
  }

  std::vector<int> machine_jobs(job_list.begin(), job_list.end());

  const double INF = std::numeric_limits<double>::infinity();

  // Dekalráljuk az állapotokat
  std::vector<std::vector<double>> c(n, std::vector<double>(T + 1, INF));
  std::vector<std::vector<double>> D(n, std::vector<double>(T + 1, INF));
  std::vector<std::vector<int>> p(n, std::vector<int>(T + 1, -1));
  std::vector<Interval> start_intervals =
      compute_possible_start_times(machine_id);

  for (int i = 0; i < n; ++i) {
    if (start_intervals[i].ES > start_intervals[i].LS) {
      for (int jobid : job_list) {
        int start = assignments[jobid].start_time;
        add_job(jobid, start, machine_id, problem.costfunc, false, false);
      }
      return false;
    }
  }
  // Joboként iterálunk
  for (int i = 0; i < n; i++) {
    int job_duration = duration(machine_jobs[i]);
    int job_resource = resource(machine_jobs[i]);
    int ES_i = start_intervals[i].ES;
    int LS_i = start_intervals[i].LS;
    int start_load = get_starting_load(ES_i);
    int end_load = get_starting_load(ES_i + job_duration);

    // Ideiglenesen hozzáadjuk az első lehetséges időpontra és kiszámoljuk a
    // költségváltozást
    double cost = add_job(machine_jobs[i], ES_i, machine_id, problem.costfunc,
                          true, true);
    c[i][ES_i] = cost;

    // Ha a sorrendben első jobnál vagyunk már meg is adhatjuk D(i,t)-t
    if (i == 0) {
      D[i][ES_i] = cost;
    }

    // A legjobb költséget fenntartjuk a p(i,t) számolásához
    double min_cost = INF;

    // Lehetséges időpontokon végig iterálunk
    for (int t = ES_i; t <= LS_i; t++) {

      // Ha már nem az első lehetséges időpontban vagyunk, akkor az előzőből
      // könnyen számolható c(i,t) is
      if (t > ES_i) {

        cost += -problem.costfunc(start_load + job_resource) +
                problem.costfunc(start_load) - problem.costfunc(end_load) +
                problem.costfunc(job_resource + end_load);

        start_load += get_event_delta(events, t);
        end_load += get_event_delta(events, t + job_duration);

        c[i][t] = cost;
      }

      // Ha az első jobot nézzük, akkor D(i,t) egyszerű
      if (i == 0) {
        D[i][t] = c[i][t];
      }

      // Egyébként a dinamikus program átmenetét használjuk
      else {
        int prev_job_duration = duration(machine_jobs[i - 1]);
        int prev_job_LS = start_intervals[i - 1].LS;
        D[i][t] =
            D[i - 1][p[i - 1][std::min(t - prev_job_duration, prev_job_LS)]] +
            c[i][t];
      }

      // p(i,t) meghatározása az alapján, hogy jobb időpontba léptünk-e vagy sem
      if (D[i][t] < min_cost) {
        min_cost = D[i][t];
        p[i][t] = t;

      } else {
        p[i][t] = p[i][t - 1];
      }
    }
  }

  // Backtracking
  int best_time = p[n - 1][start_intervals[n - 1].LS];
  add_job(machine_jobs[n - 1], best_time, machine_id, problem.costfunc, false,
          false);

  for (int i = n - 2; i >= 0; i--) {
    if (best_time - duration(machine_jobs[i]) > 0) {
      best_time = std::min(best_time - duration(machine_jobs[i]),
                           start_intervals[i].LS);
    } else {
      best_time = 0;
    }
    best_time = p[i][best_time];
    add_job(machine_jobs[i], best_time, machine_id, problem.costfunc, false,
            false);
  }
  return true;
}

std::vector<double> Schedule::get_job_scores(std::string method,
                                             bool normalized) {
  int n = problem.jobs.size();
  std::vector<double> scores(n);

  if (method == "cost_change_while_removing") {
    for (int i = 0; i < n; ++i) {
      if (duration(i) > 0 && normalized) {
        scores[i] = -remove_job(i, problem.costfunc, true, true) / duration(i);
      } else {
        scores[i] = -remove_job(i, problem.costfunc, true, true);
      }
    }
  }
  if (method == "resource*average_resource") {
    for (int i = 0; i < n; ++i) {
      if (duration(i) == 0) {
        scores[i] = 0;
        continue;
      }
      double average_resource = 0;
      int current_time = start_time(i);
      int completion = completion_time(i);
      int current_load = get_starting_load(current_time) - resource(i);

      auto it = events.upper_bound(current_time);

      for (; it != events.end() && it->first < completion; ++it) {
        int time = it->first;
        int delta = it->second;
        average_resource +=
            ((time - current_time) * current_load) / double(duration(i));

        current_load += delta;
        current_time = time;
      }
      average_resource +=
          ((completion - current_time) * current_load) / double(duration(i));
      scores[i] = resource(i) * average_resource;
    }
  }
  return scores;
}

std::vector<double> Schedule::get_machine_scores(std::string method) {
  int m = problem.machines;
  std::vector<double> scores(problem.machines);
  if (method == "space") {
    for (int i = 0; i < m; ++i) {
      scores[i] = machine_space[i];
    }
  }
  return scores;
}

void Schedule::best_start_times() {
  double old_cost;
  double new_cost = evaluate_schedule(problem.costfunc, 0, T);

  do {
    old_cost = new_cost;

    for (int m = 0; m < problem.machines; ++m) {
      best_start_times_on_machine(m);
    }

    new_cost = evaluate_schedule(problem.costfunc, 0, T);

  } while (new_cost < old_cost);
}

bool Schedule::swap_heuristic(std::string method, bool normalized,
                              int &successful_swaps, int &unsuccessful_swaps,
                              int possible_swaps,
                              double bound_for_unsuccessful_swaps_job_rate) {
  bool any_improvement = false;
  int swap_count = 0;
  while (swap_count < possible_swaps) {
    std::vector<double> scores = get_job_scores(method, normalized);

    std::vector<int> order = sort_by_key(
        problem.jobs, [&](const Job &job) { return scores[job.id]; },
        Order::Ascending);

    int n = scores.size();
    int i = 0;
    int j = n - 1;

    bool not_improvement = true;
    double old_cost = evaluate_schedule(problem.costfunc, 0, T);

    // Ellenőrzi a közvetlen precedence-élek sorrendjét
    // az adott gépen.
    auto valid_machine_order = [&](int machine_id) -> bool {
      if (!problem.with_precedences) {
        return true;
      }

      std::vector<int> position(problem.jobs.size(), -1);

      int index = 0;
      for (int job : jobs_on_machines[machine_id]) {
        position[job] = index++;
      }

      for (int job : jobs_on_machines[machine_id]) {
        for (int predecessor : problem.jobs[job].pred) {
          // Ha a predecessor is ezen a gépen van,
          // akkor korábban kell szerepelnie.
          if (position[predecessor] != -1 &&
              position[predecessor] >= position[job]) {
            return false;
          }
        }
      }

      return true;
    };

    while (not_improvement && i < j &&
           i < (n * bound_for_unsuccessful_swaps_job_rate)) {

      int small_job = order[i];
      int large_job = order[j];

      int small_start = assignments[small_job].start_time;
      int large_start = assignments[large_job].start_time;

      int small_m = assignments[small_job].machine_id;
      int large_m = assignments[large_job].machine_id;

      // Eredeti állapot mentése
      auto old_jobs_machines = jobs_on_machines;
      auto old_assignments = assignments;
      auto old_events = events;
      auto old_machine_space = machine_space;

      auto restore = [&]() {
        jobs_on_machines = old_jobs_machines;
        assignments = old_assignments;
        events = old_events;
        machine_space = old_machine_space;
      };

      int diff = duration(large_job) - duration(small_job);

      bool can_be_scheduled =
          small_m == large_m || (diff >= 0 ? machine_space[small_m] >= diff
                                           : machine_space[large_m] >= -diff);

      bool feasible = false;

      if (can_be_scheduled) {

        // Jobok eltávolítása
        remove_job(large_job, problem.costfunc, false, false);
        remove_job(small_job, problem.costfunc, false, false);

        // Gépek és ideiglenes kezdési időpontok cseréje
        add_job(small_job, large_start, large_m, problem.costfunc, false,
                false);

        add_job(large_job, small_start, small_m, problem.costfunc, false,
                false);

        // Pozíciók cseréje
        if (small_m == large_m) {
          auto &machine_jobs = jobs_on_machines[small_m];

          auto it_small =
              std::find(machine_jobs.begin(), machine_jobs.end(), small_job);

          auto it_large =
              std::find(machine_jobs.begin(), machine_jobs.end(), large_job);

          std::iter_swap(it_small, it_large);

        } else {
          auto &small_list = jobs_on_machines[small_m];
          auto &large_list = jobs_on_machines[large_m];

          auto it_small =
              std::find(small_list.begin(), small_list.end(), small_job);

          auto it_large =
              std::find(large_list.begin(), large_list.end(), large_job);

          *it_small = large_job;
          *it_large = small_job;
        }

        // ÚJ: precedence-sorrend ellenőrzése a DP előtt
        bool order_valid =
            valid_machine_order(small_m) && valid_machine_order(large_m);

        if (order_valid) {

          if (small_m == large_m) {
            feasible = best_start_times_on_machine(small_m);

          } else if (duration(small_job) < duration(large_job)) {

            feasible = best_start_times_on_machine(small_m);

            if (feasible) {
              feasible = best_start_times_on_machine(large_m);
            }

          } else {

            feasible = best_start_times_on_machine(large_m);

            if (feasible) {
              feasible = best_start_times_on_machine(small_m);
            }
          }
        }

        // Csak megengedett jelöltet értékelünk
        if (feasible) {
          double new_cost = evaluate_schedule(problem.costfunc, 0, T);

          if (new_cost < old_cost) {
            not_improvement = false;
            ++successful_swaps;
          } else {
            ++unsuccessful_swaps;
          }
        }

        // Ha nem javított vagy nem megengedett,
        // visszaállítjuk az eredeti állapotot.
        if (not_improvement) {
          restore();
        }
      }

      if (not_improvement) {
        if (i == n - j) {
          --j;
        } else {
          ++i;
        }
      }
    }

    if (not_improvement) {
      break;
    }

    any_improvement = true;
    ++swap_count;
  }

  return any_improvement;
}

bool Schedule::rescheduling_heuristics(std::string method, bool normalized,
                                       int max_jobs_to_try,
                                       int &n_successful_reschedules,
                                       int &n_unsuccessful_reschedules) {
  auto job_scores = get_job_scores(method, normalized);

  if (job_scores.empty() || max_jobs_to_try <= 0) {
    return false;
  }

  // Jobok rendezése csökkenő score szerint
  std::vector<int> job_order = sort_by_key(
      problem.jobs, [&](const Job &job) { return job_scores[job.id]; },
      Order::Descending);

  const double old_cost = evaluate_schedule(problem.costfunc, 0, T);

  // Az eredeti ütemezés mentése
  auto original_assignments = assignments;
  auto original_events = events;
  auto original_jobs = jobs_on_machines;
  auto original_space = machine_space;

  int limit = std::min(max_jobs_to_try, static_cast<int>(job_order.size()));

  // Jobok kipróbálása score szerinti sorrendben
  for (int k = 0; k < limit; ++k) {

    int job_candidate = job_order[k];

    // Minden jobnál az eredeti állapotból indulunk
    assignments = original_assignments;
    events = original_events;
    jobs_on_machines = original_jobs;
    machine_space = original_space;

    int old_machine = assignments[job_candidate].machine_id;

    double best_cost = old_cost;
    int best_machine = -1;
    int best_position = -1;

    // A legjobb teljes állapot kezdetben az eredeti
    auto best_assignments = original_assignments;
    auto best_events = original_events;
    auto best_jobs = original_jobs;
    auto best_space = original_space;

    // Kiválasztott job eltávolítása
    remove_job(job_candidate, problem.costfunc, false, false);

    jobs_on_machines[old_machine].remove(job_candidate);

    // A régi gép újraoptimalizálása
    bool removal_feasible = best_start_times_on_machine(old_machine);

    if (!removal_feasible) {
      continue;
    }

    // Közös kiinduló állapot az adott job
    // összes beszúrási lehetőségéhez
    auto base_assignments = assignments;
    auto base_events = events;
    auto base_jobs = jobs_on_machines;
    auto base_space = machine_space;

    // Minden gép kipróbálása
    for (int m = 0; m < problem.machines; ++m) {

      // Kapacitásellenőrzés
      if (base_space[m] < duration(job_candidate)) {
        continue;
      }

      int n = static_cast<int>(base_jobs[m].size());

      int max_pred = -1;
      int min_succ = n;

      int index = 0;

      // Megengedett beszúrási pozíciók
      // meghatározása a precedenciák alapján
      for (int other : base_jobs[m]) {

        if (problem.is_predecessor(other, job_candidate)) {
          max_pred = index;
        }

        if (problem.is_predecessor(job_candidate, other)) {
          min_succ = std::min(min_succ, index);
        }

        ++index;
      }

      int first_pos = max_pred + 1;
      int last_pos = min_succ;

      if (first_pos > last_pos) {
        continue;
      }

      // Minden megengedett beszúrási
      // pozíció kipróbálása
      for (int pos = first_pos; pos <= last_pos; ++pos) {

        // Az adott job eltávolítása utáni
        // kiinduló állapot visszaállítása
        assignments = base_assignments;
        events = base_events;
        jobs_on_machines = base_jobs;
        machine_space = base_space;

        // Job beszúrása a kiválasztott pozícióba
        auto &machine_jobs = jobs_on_machines[m];

        auto it = machine_jobs.begin();
        std::advance(it, pos);

        machine_jobs.insert(it, job_candidate);

        // Ideiglenes kezdési időpont;
        // a DP újraoptimalizálja
        add_job(job_candidate, 0, m, problem.costfunc, false, false);

        // Optimális kezdési idők keresése
        // az adott gépen és sorrendben
        bool feasible = best_start_times_on_machine(m);

        if (!feasible) {
          continue;
        }

        double new_cost = evaluate_schedule(problem.costfunc, 0, T);

        // Az adott job legjobb
        // áthelyezésének mentése
        if (new_cost < best_cost) {

          best_cost = new_cost;
          best_machine = m;
          best_position = pos;

          best_assignments = assignments;
          best_events = events;
          best_jobs = jobs_on_machines;
          best_space = machine_space;
        }
      }
    }

    // Ha az adott jobbal találtunk javulást,
    // elfogadjuk a legjobb áthelyezést
    if (best_machine != -1) {
      ++n_successful_reschedules;
      assignments = best_assignments;
      events = best_events;
      jobs_on_machines = best_jobs;
      machine_space = best_space;

      return true;
    }
  }

  // Egyetlen kipróbált jobbal sem találtunk javulást
  assignments = original_assignments;
  events = original_events;
  jobs_on_machines = original_jobs;
  machine_space = original_space;
  ++n_unsuccessful_reschedules;

  return false;
}

// Kiíró metódus
void Schedule::print(std::function<double(int)> costfunc) {
  std::cout << "Schedule:\n";
  int n = assignments.size();
  for (int j = 0; j < n; ++j) {
    std::cout << "Job " << j << " -> Machine " << assignments[j].machine_id
              << ", Start time " << assignments[j].start_time << "\n";
  }

  std::cout << "\nTotal cost = " << evaluate_schedule(costfunc, 0, T) << "\n";
  std::cout << "Project duration = " << T << "\n";
}

Instance::Instance(SchedulingProblem problem, bool best_start_times_at_start,
                   int possible_swaps,
                   double bound_for_unsuccessful_swaps_job_rate,
                   int bound_for_possible_reschedules,
                   int bound_for_unsuccessful_reschedules,
                   std::string heuristic_order,
                   int max_iterations_with_failed_reschedules)
    : problem(std::move(problem)),
      solution(this->problem, this->problem.solve()),
      best_start_times_at_start(best_start_times_at_start),
      possible_swaps(possible_swaps),
      bound_for_unsuccessful_swaps_job_rate(
          bound_for_unsuccessful_swaps_job_rate),
      bound_for_possible_reschedules(bound_for_possible_reschedules),
      bound_for_unsuccessful_reschedules(bound_for_unsuccessful_reschedules),
      max_iterations_with_failed_reschedules(
          max_iterations_with_failed_reschedules),
      heuristic_order(std::move(heuristic_order)), max_iterations(500) {
  makespan = solution.T;
  initial_cost =
      solution.evaluate_schedule(this->problem.costfunc, 0, solution.T);
  final_cost = initial_cost;
}

void Instance::run() {
  using Clock = std::chrono::steady_clock;
  auto start = Clock::now();

  double total_swap_runtime = 0.0;
  double total_reschedule_runtime = 0.0;

  int swap_calls = 0;
  int reschedule_calls = 0;
  bool normalized = (heuristic_order != "N");

  initial_cost = solution.evaluate_schedule(problem.costfunc, 0, solution.T);

  if (best_start_times_at_start) {
    auto t0 = Clock::now();
    solution.best_start_times();
    auto t1 = Clock::now();

    best_start_times_runtime = std::chrono::duration<double>(t1 - t0).count();
  }

  cost_per_iteration.clear();
  cost_per_iteration.push_back(
      solution.evaluate_schedule(problem.costfunc, 0, solution.T));

  iterations = 0;
  for (int i = 0; i < max_iterations; ++i) {
    double old_cost =
        solution.evaluate_schedule(problem.costfunc, 0, solution.T);

    int reschedule_try = 0;
    if (heuristic_order != "R" && heuristic_order != "D") {
      if (heuristic_order == "ACR") {
        auto start_1 = Clock::now();
        // A heurisztikák végrehajtása
        solution.swap_heuristic("resource*average_resource", normalized,
                                n_successful_swaps_cwr,
                                n_unsuccessful_swaps_cwr, possible_swaps,
                                bound_for_unsuccessful_swaps_job_rate);

        auto end_1 = Clock::now();
        total_swap_runtime +=
            std::chrono::duration<double>(end_1 - start_1).count();
        ++swap_calls;

        auto start_2 = Clock::now();

        solution.swap_heuristic("cost_change_while_removing", normalized,
                                n_successful_swaps_arr,
                                n_unsuccessful_swaps_arr, possible_swaps,
                                bound_for_unsuccessful_swaps_job_rate);

        auto end_2 = Clock::now();
        total_swap_runtime +=
            std::chrono::duration<double>(end_2 - start_2).count();
        ++swap_calls;
      } else {
        auto start_1 = Clock::now();
        // A heurisztikák végrehajtása
        solution.swap_heuristic("cost_change_while_removing", normalized,
                                n_successful_swaps_cwr,
                                n_unsuccessful_swaps_cwr, possible_swaps,
                                bound_for_unsuccessful_swaps_job_rate);

        auto end_1 = Clock::now();
        total_swap_runtime +=
            std::chrono::duration<double>(end_1 - start_1).count();
        ++swap_calls;

        auto start_2 = Clock::now();

        solution.swap_heuristic("resource*average_resource", normalized,
                                n_successful_swaps_arr,
                                n_unsuccessful_swaps_arr, possible_swaps,
                                bound_for_unsuccessful_swaps_job_rate);

        auto end_2 = Clock::now();
        total_swap_runtime +=
            std::chrono::duration<double>(end_2 - start_2).count();
        ++swap_calls;
      }
    }

    int old_reschedules = n_successful_reschedule_candidates;
    if (reschedule_try < max_iterations_with_failed_reschedules) {
      if (heuristic_order != "D" && heuristic_order != "CA") {
        for (int j = 0; j < bound_for_possible_reschedules; ++j) {

          auto start = Clock::now();

          solution.rescheduling_heuristics(
              "cost_change_while_removing", normalized,
              bound_for_unsuccessful_reschedules,
              n_successful_reschedule_candidates,
              n_unsuccessful_reschedule_candidates);

          auto end = Clock::now();
          total_reschedule_runtime +=
              std::chrono::duration<double>(end - start).count();
          ++reschedule_calls;
        }
      }
    }

    if (old_reschedules < n_successful_reschedule_candidates) {
      reschedule_try = 0;
    } else {
      reschedule_try++;
    }

    if (heuristic_order == "CARD") {
      solution.best_start_times();
    }

    double new_cost =
        solution.evaluate_schedule(problem.costfunc, 0, solution.T);

    cost_per_iteration.push_back(new_cost);
    ++iterations;

    if (new_cost >= old_cost) {
      break;
    }
  }

  final_cost = solution.evaluate_schedule(problem.costfunc, 0, solution.T);

  makespan = solution.T;

  n_successful_swaps = n_successful_swaps_cwr + n_successful_swaps_arr;
  n_unsuccessful_swaps = n_unsuccessful_swaps_cwr + n_unsuccessful_swaps_arr;
  avg_swap_runtime = swap_calls > 0 ? total_swap_runtime / swap_calls : 0.0;

  avg_reschedule_runtime =
      reschedule_calls > 0 ? total_reschedule_runtime / reschedule_calls : 0.0;

  if (initial_cost != 0.0) {
    improve_percentage = 100.0 * (initial_cost - final_cost) / initial_cost;
  }

  auto end = Clock::now();

  runtime = std::chrono::duration<double>(end - start).count();
}

void Instance::print() {
  std::cout << "\n========== INSTANCE RESULTS ==========\n";

  std::cout << "\nProblem:\n";
  std::cout << "Jobs: " << problem.jobs.size() << '\n';
  std::cout << "Machines: " << problem.machines << '\n';
  std::cout << "Precedences: " << (problem.with_precedences ? "Yes" : "No")
            << '\n';
  std::cout << "Makespan: " << makespan << '\n';

  std::cout << "\nParameters:\n";
  std::cout << "Best start times at start: "
            << (best_start_times_at_start ? "Yes" : "No") << '\n';
  std::cout << "Possible swaps: " << possible_swaps << '\n';
  std::cout << "Unsuccessful swap job rate bound: "
            << bound_for_unsuccessful_swaps_job_rate << '\n';
  std::cout << "Possible reschedules per iteration: "
            << bound_for_possible_reschedules << '\n';
  std::cout << "Max jobs to try per reschedule: "
            << bound_for_unsuccessful_reschedules << '\n';
  std::cout << "Max iterations: " << max_iterations << '\n';

  std::cout << "\nObjective:\n";
  std::cout << "Initial cost: " << initial_cost << '\n';
  std::cout << "Final cost: " << final_cost << '\n';
  std::cout << "Improvement: " << improve_percentage << "%\n";
  std::cout << "Iterations: " << iterations << '\n';

  std::cout << "\nSwap heuristic:\n";
  std::cout << "Successful swaps (cost change while removing): "
            << n_successful_swaps_cwr << '\n';
  std::cout << "Unsuccessful swaps (cost change while removing): "
            << n_unsuccessful_swaps_cwr << '\n';
  std::cout << "Successful swaps (resource * average resource): "
            << n_successful_swaps_arr << '\n';
  std::cout << "Unsuccessful swaps (resource * average resource): "
            << n_unsuccessful_swaps_arr << '\n';
  std::cout << "Total successful swaps: " << n_successful_swaps << '\n';
  std::cout << "Total unsuccessful swaps: " << n_unsuccessful_swaps << '\n';

  std::cout << "\nRescheduling heuristic:\n";
  std::cout << "Successful job candidates: "
            << n_successful_reschedule_candidates << '\n';
  std::cout << "Unsuccessful job candidates: "
            << n_unsuccessful_reschedule_candidates << '\n';

  std::cout << "\nRuntime (seconds):\n";
  std::cout << "Total runtime: " << runtime << '\n';
  std::cout << "Initial best start times runtime: " << best_start_times_runtime
            << '\n';
  std::cout << "Average swap call runtime: " << avg_swap_runtime << '\n';
  std::cout << "Average rescheduling call runtime: " << avg_reschedule_runtime
            << '\n';

  std::cout << "\nCost per iteration:\n";
  for (std::size_t i = 0; i < cost_per_iteration.size(); ++i) {
    std::cout << "Iteration " << i << ": " << cost_per_iteration[i] << '\n';
  }

  std::cout << "Feasible schedule: " << (is_feasible() ? "Yes" : "No") << '\n';

  std::cout << "======================================\n";
}

bool Instance::is_feasible() const {
  const int n = problem.jobs.size();
  const int m = problem.machines;
  const int T = solution.T;

  const auto &assignments = solution.assignments;

  if (assignments.size() != problem.jobs.size()) {
    std::cerr << "Invalid number of assignments.\n";
    return false;
  }

  std::vector<std::vector<int>> machine_jobs(m);

  // Check assignments and time horizon
  for (int i = 0; i < n; ++i) {
    int machine = assignments[i].machine_id;
    int start = assignments[i].start_time;
    long long end = static_cast<long long>(start) + problem.jobs[i].duration;

    if (machine < 0 || machine >= m) {
      std::cerr << "Invalid machine for job " << i << '\n';
      return false;
    }

    if (start < 0 || end > T) {
      std::cerr << "Invalid starting or completion time "
                << "for job " << i << '\n';
      return false;
    }

    // Zero-duration jobs occupy no time interval.
    if (problem.jobs[i].duration > 0) {
      machine_jobs[machine].push_back(i);
    }
  }

  // Check machine capacity constraints
  for (int k = 0; k < m; ++k) {
    auto &jobs = machine_jobs[k];

    std::sort(jobs.begin(), jobs.end(), [&](int a, int b) {
      return assignments[a].start_time < assignments[b].start_time;
    });

    for (size_t j = 1; j < jobs.size(); ++j) {
      int a = jobs[j - 1];
      int b = jobs[j];

      long long completion_a =
          static_cast<long long>(assignments[a].start_time) +
          problem.jobs[a].duration;

      if (completion_a > assignments[b].start_time) {
        std::cerr << "Overlap on machine " << k << " between jobs " << a
                  << " and " << b << '\n';
        return false;
      }
    }
  }

  // Check precedence constraints
  if (problem.with_precedences) {
    for (int i = 0; i < n; ++i) {
      for (int j : problem.jobs[i].pred) {
        long long completion_j =
            static_cast<long long>(assignments[j].start_time) +
            problem.jobs[j].duration;

        if (completion_j > assignments[i].start_time) {
          std::cerr << "Precedence violation: " << j << " -> " << i << '\n';
          return false;
        }
      }
    }
  }

  return true;
}

void Instance::print_json() const {
  std::cout << std::setprecision(17);
  std::cout << "{\n";

  std::cout << "\"jobs\": " << problem.jobs.size() << ",\n";
  std::cout << "\"machines\": " << problem.machines << ",\n";
  std::cout << "\"precedences\": "
            << (problem.with_precedences ? "true" : "false") << ",\n";
  std::cout << "\"makespan\": " << makespan << ",\n";

  std::cout << "\"initial_cost\": " << initial_cost << ",\n";
  std::cout << "\"cost_after_dp\": " << cost_per_iteration.at(0) << ",\n";
  std::cout << "\"final_cost\": " << final_cost << ",\n";
  std::cout << "\"improvement\": " << improve_percentage << ",\n";
  std::cout << "\"iterations\": " << iterations << ",\n";

  std::cout << "\"successful_swaps_cwr\": " << n_successful_swaps_cwr << ",\n";
  std::cout << "\"unsuccessful_swaps_cwr\": " << n_unsuccessful_swaps_cwr
            << ",\n";
  std::cout << "\"successful_swaps_arr\": " << n_successful_swaps_arr << ",\n";
  std::cout << "\"unsuccessful_swaps_arr\": " << n_unsuccessful_swaps_arr
            << ",\n";

  std::cout << "\"successful_reschedule_candidates\": "
            << n_successful_reschedule_candidates << ",\n";
  std::cout << "\"unsuccessful_reschedule_candidates\": "
            << n_unsuccessful_reschedule_candidates << ",\n";

  std::cout << "\"runtime\": " << runtime << ",\n";
  std::cout << "\"initial_dp_runtime\": " << best_start_times_runtime << ",\n";
  std::cout << "\"avg_swap_runtime\": " << avg_swap_runtime << ",\n";
  std::cout << "\"avg_reschedule_runtime\": " << avg_reschedule_runtime
            << ",\n";

  std::cout << "\"feasible\": " << (is_feasible() ? "true" : "false") << ",\n";

  std::cout << "\"cost_per_iteration\": [";
  for (size_t i = 0; i < cost_per_iteration.size(); ++i) {
    if (i > 0)
      std::cout << ", ";
    std::cout << cost_per_iteration[i];
  }
  std::cout << "],\n";

  std::cout << "\"assignments\": [\n";
  for (size_t i = 0; i < solution.assignments.size(); ++i) {
    const auto &a = solution.assignments[i];

    if (i > 0)
      std::cout << ",\n";

    std::cout << "{\"job\": " << i << ", \"machine\": " << a.machine_id
              << ", \"start_time\": " << a.start_time << "}";
  }
  std::cout << "\n]\n";

  std::cout << "}\n";
}
