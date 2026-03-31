#include <iostream>
#include <fstream>
#include <string>
#include "addressbook.pb.h"

using namespace tutorial;

// Serialize AddressBook to binary format
std::string serialize_to_protobuf(const AddressBook& address_book) {
  std::string output;
  if (!address_book.SerializeToString(&output)) {
    throw std::runtime_error("Failed to serialize address book");
  }
  return output;
}

// Deserialize binary data to AddressBook
AddressBook deserialize_from_protobuf(const std::string& data) {
  AddressBook address_book;
  if (!address_book.ParseFromString(data)) {
    throw std::runtime_error("Failed to parse address book");
  }
  return address_book;
}

// Print the contents of an AddressBook
void print_address_book(const AddressBook& address_book) {
  for (const Person& person : address_book.people()) {
    std::cout << "Person ID: " << person.id() << "\n";
    std::cout << "  Name: " << person.name() << "\n";
    std::cout << "  Email: " << person.email() << "\n";

    const Address& addr = person.address();
    std::cout << "  Address:\n";
    std::cout << "    Street: " << addr.street() << "\n";
    std::cout << "    City: " << addr.city() << "\n";
    std::cout << "    State: " << addr.state() << "\n";
    std::cout << "    ZIP: " << addr.zip_code() << "\n";

    for (const PhoneNumber& phone : person.phones()) {
      std::cout << "  Phone: " << phone.number();
      std::cout << " (" << phone.type() << ")\n";
    }
  }
}

int main() {
  GOOGLE_PROTOBUF_VERIFY_VERSION;

  // Create a sample address book
  AddressBook address_book;
  
  Person* person = address_book.add_people();
  person->set_name("John Doe");
  person->set_id(1234);
  person->set_email("john@example.com");

  Address* address = person->mutable_address();
  address->set_street("123 Main St");
  address->set_city("Anytown");
  address->set_state("CA");
  address->set_zip_code("12345");

  PhoneNumber* phone1 = person->add_phones();
  phone1->set_number("555-1234");
  phone1->set_type("HOME");

  PhoneNumber* phone2 = person->add_phones();
  phone2->set_number("555-5678");
  phone2->set_type("WORK");

  // Serialize the data
  std::string serialized_data = serialize_to_protobuf(address_book);
  std::cout << "Serialized data size: " << serialized_data.size() << " bytes\n";

  // Deserialize the data
  AddressBook parsed_book = deserialize_from_protobuf(serialized_data);

  // Print the parsed data
  std::cout << "\nParsed Address Book:\n";
  print_address_book(parsed_book);

  google::protobuf::ShutdownProtobufLibrary();
  return 0;
}