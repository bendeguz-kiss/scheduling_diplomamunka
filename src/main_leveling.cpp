#include "resource_leveling.h"

double quadratic(int load) {
    return 1.0 * load * load;
}

void read_instance(
    const std::string& filename,
    std::vector<int>& durations,
    std::vector<int>& resources,
    std::vector<std::vector<int>>& pred,
    std::vector<std::vector<int>>& succ)
{
    std::ifstream file(filename);

    if (!file.is_open()) {
        throw std::runtime_error("Cannot open instance file");
    }

    int n, k;
    file >> n >> k;

    durations.resize(n);
    resources.resize(n);
    pred.assign(n, {});
    succ.assign(n, {});

    for (int i = 0; i < n; ++i) {
        file >> durations[i];
    }

    for (int i = 0; i < n; ++i) {
        file >> resources[i];
    }

    for (int i = 0; i < k; ++i) {
        int u, v;
        file >> u >> v;

        succ[u].push_back(v);
        pred[v].push_back(u);
    }
}

int main(int argc, char* argv[]) {

    if (argc != 12) {
        std::cerr << "Invalid number of arguments\n";
        return 1;
    }

    std::string filename = argv[1];
    int machines = std::stoi(argv[2]);
    bool initial_dp = std::stoi(argv[3]) != 0;
    int possible_swaps = std::stoi(argv[4]);
    double swap_rate = std::stod(argv[5]);
    int possible_reschedules = std::stoi(argv[6]);
    int max_jobs_to_try = std::stoi(argv[7]);
    std::string heuristic_order = argv[8];
    int max_failed_iterations = std::stoi(argv[9]);
    std::string objective = argv[10];
    double K = std::stod(argv[11]);

    std::function<double(int)> costfunc;

    if (objective == "classical") {
        costfunc = [](int load) {
            return 1.0 * load * load;
        };
    }
    else if (objective == "positive") {
        costfunc = [K](int load) {
            return std::max(0.0, load - K);
        };
    }
    else {
        std::cerr << "Unknown objective function\n";
        return 1;
    }

    std::vector<int> durations;
    std::vector<int> resources;
    std::vector<std::vector<int>> pred;
    std::vector<std::vector<int>> succ;

    read_instance(filename, durations, resources, pred, succ);

    SchedulingProblem problem(
        machines, durations, resources, costfunc, pred, succ
    );

    Instance solution(
        problem,
        initial_dp,
        possible_swaps,
        swap_rate,
        possible_reschedules,
        max_jobs_to_try,
        heuristic_order,
        max_failed_iterations
    );

    solution.run();
    solution.print_json();

    return 0;
}
