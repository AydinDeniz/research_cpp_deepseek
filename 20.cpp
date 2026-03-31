#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <sstream>
#include <iomanip>

using namespace std;

struct Student {
    string id;
    string name;
    vector<double> grades;
    double average;
    int rank;
};

class GradeProcessor {
public:
    vector<Student> readCSV(const string& filename) {
        vector<Student> students;
        ifstream file(filename);
        
        if (!file.is_open()) {
            cerr << "Error opening file: " << filename << endl;
            return students;
        }

        string line;
        getline(file, line); // Skip header

        while (getline(file, line)) {
            Student student;
            stringstream ss(line);
            string token;
            vector<string> tokens;

            while (getline(ss, token, ',')) {
                tokens.push_back(token);
            }

            if (tokens.size() < 3) {
                cerr << "Invalid record: " << line << endl;
                continue;
            }

            student.id = tokens[0];
            student.name = tokens[1];

            try {
                for (size_t i = 2; i < tokens.size(); ++i) {
                    student.grades.push_back(stod(tokens[i]));
                }
            } catch (const exception& e) {
                cerr << "Invalid grade format: " << line << endl;
                continue;
            }

            // Calculate average
            double sum = 0.0;
            for (double grade : student.grades) {
                sum += grade;
            }
            student.average = sum / student.grades.size();

            students.push_back(student);
        }

        return students;
    }

    void calculateRanks(vector<Student>& students) {
        sort(students.begin(), students.end(),
            [](const Student& a, const Student& b) {
                return a.average > b.average;
            });

        int current_rank = 1;
        for (size_t i = 0; i < students.size(); ++i) {
            if (i > 0 && students[i].average < students[i-1].average) {
                current_rank = i + 1;
            }
            students[i].rank = current_rank;
        }
    }

    void printReport(const vector<Student>& students) {
        const int id_width = 8;
        const int name_width = 15;
        const int grades_width = 20;
        const int avg_width = 10;
        const int rank_width = 6;

        cout << left 
             << setw(id_width) << "ID" << " | "
             << setw(name_width) << "Name" << " | "
             << setw(grades_width) << "Grades" << " | "
             << setw(avg_width) << "Average" << " | "
             << setw(rank_width) << "Rank" << endl;

        cout << string(id_width + name_width + grades_width + avg_width + rank_width + 10, '-') << endl;

        for (const auto& student : students) {
            stringstream grades_ss;
            for (double grade : student.grades) {
                grades_ss << fixed << setprecision(1) << grade << " ";
            }

            cout << left
                 << setw(id_width) << student.id << " | "
                 << setw(name_width) << student.name << " | "
                 << setw(grades_width) << grades_ss.str() << " | "
                 << setw(avg_width) << fixed << setprecision(2) << student.average << " | "
                 << setw(rank_width) << student.rank << endl;
        }
    }
};

int main() {
    GradeProcessor processor;
    auto students = processor.readCSV("grades.csv");
    
    if (!students.empty()) {
        processor.calculateRanks(students);
        processor.printReport(students);
    } else {
        cout << "No valid student records found." << endl;
    }

    return 0;
}